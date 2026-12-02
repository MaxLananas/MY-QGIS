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


def main(argv: list[str]) -> int:
    workflows = [
        ".github/workflows/build-perf.yml",
        ".github/workflows/perf-bench.yml",
    ]
    all_problems = []
    for wf in workflows:
        if os.path.exists(wf):
            all_problems.extend(lint_file(wf))
    for p in all_problems:
        print(f"::error::{p}" if "GITHUB_ACTIONS" in os.environ else p)
    if all_problems:
        print(f"{len(all_problems)} workflow shell problem(s) found")
        return 1
    print("workflow shell lint OK")
    return 0


if __name__ == "__main__":
    sys.exit(main(sys.argv[1:]))
