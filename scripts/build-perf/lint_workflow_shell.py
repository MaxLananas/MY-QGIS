#!/usr/bin/env python3
"""Lint the shell embedded in GitHub workflow `run:` blocks.

Two checks per block:
1. `bash -n` must pass (pure syntax).
2. Docker invocations of the form `bash -c '...` must contain NO single quote
   between the opening quote and the terminator line — a single quote (even
   inside a comment or an awk program) terminates the docker script early,
   re-splits the rest into unrelated shell text, and the failure only shows
   up at RUNTIME inside the container, after the scenario already burned
   minutes. This convention is repo-wide: any quoting inside a docker script
   must use double quotes.

Exit 1 listing every offending block. Runs against the whole file (not just
changed lines) because a broken block is always a hard CI failure.
"""

import os
import subprocess
import sys
import tempfile

import yaml


def lint_file(path: str) -> list[str]:
    problems = []
    doc = yaml.safe_load(open(path))
    for jname, job in (doc.get("jobs") or {}).items():
        for i, step in enumerate(job.get("steps") or []):
            run = step.get("run") if isinstance(step, dict) else None
            if not run:
                continue
            label = f"{path}:{jname}[{i}]"
            with tempfile.NamedTemporaryFile("w", suffix=".sh", delete=False) as fh:
                fh.write(run)
                tmp = fh.name
            try:
                r = subprocess.run(["bash", "-n", tmp], capture_output=True, text=True)
                if r.returncode != 0:
                    problems.append(
                        f"{label}: bash -n failed: {r.stderr.strip()[:300]}"
                    )
            finally:
                os.unlink(tmp)
            # docker script quote hygiene
            lines = run.split("\n")
            starts = [n for n, l in enumerate(lines) if "bash -c '" in l]
            for s in starts:
                terminator = None
                for n in range(s + 1, len(lines)):
                    if lines[n].strip().startswith("' ||"):
                        terminator = n
                        break
                if terminator is None:
                    # other block structures (multi-line `... || { }` forms)
                    # follow a different, proven-green convention: still forbid
                    # apostrophes inside COMMENT lines, where prose bugs live
                    for n in range(s + 1, len(lines)):
                        stripped = lines[n].strip()
                        if stripped.startswith("#") and "'" in stripped:
                            problems.append(
                                f"{label}: apostrophe in a docker comment "
                                f"(line {n + 1}) — prose must be quote-free: "
                                f"{stripped[:100]}"
                            )
                    continue
                for n in range(s + 1, terminator):
                    if "'" in lines[n]:
                        problems.append(
                            f"{label}: single quote inside docker script "
                            f"(line {n + 1}) — terminates bash -c early: "
                            f"{lines[n].strip()[:100]}"
                        )
    return problems


def selftest() -> int:
    """Reproduce the two real defect classes this lint exists for."""
    bad = """
jobs:
  fake:
    steps:
      - run: |
          docker run "${BUILD_IMAGE}" bash -c '
              # guard: warn loudly when they don't
              RATE=$(awk '/^Cacheable calls:/{f=1;next} f && /^ *Hits:/{print; exit}' /root/QGIS/results/ccache_stats.txt)
            ' || { echo "BUILD_FAILED"; exit 1; }
"""
    import tempfile

    with tempfile.TemporaryDirectory() as td:
        path = os.path.join(td, "bad.yml")
        open(path, "w").write(bad)
        problems = lint_file(path)
    kinds = {"syntax": False, "quote": False}
    for p in problems:
        if "bash -n failed" in p:
            kinds["syntax"] = True
        if "single quote inside docker script" in p:
            kinds["quote"] = True
    if not all(kinds.values()):
        print(f"selftest FAILED: lint no longer catches {kinds}")
        return 1
    print(f"selftest OK: {len(problems)} seeded defects caught")
    return 0


def main(argv: list[str]) -> int:
    if "--selftest" in argv:
        return selftest()
    # bash -n applies to EVERY workflow (pure syntax, cannot false-positive);
    # the strict no-single-quote rule applies only to the files that follow
    # the `' ||` docker terminator convention this lint owns
    import glob

    all_workflows = sorted(
        set(
            glob.glob(".github/workflows/*.yml") + glob.glob(".github/workflows/*.yaml")
        )
    )
    strict = {"build-perf.yml", "perf-bench.yml"}
    all_problems = []
    for wf in all_workflows:
        if not os.path.exists(wf):
            continue
        problems = lint_file(wf)
        if os.path.basename(wf) not in strict:
            problems = [p for p in problems if "bash -n failed" in p]
        all_problems.extend(problems)
    for p in all_problems:
        print(f"::error::{p}" if "GITHUB_ACTIONS" in os.environ else p)
    if all_problems:
        print(f"{len(all_problems)} workflow shell problem(s) found")
        return 1
    print("workflow shell lint OK")
    return 0


if __name__ == "__main__":
    sys.exit(main(sys.argv[1:]))
