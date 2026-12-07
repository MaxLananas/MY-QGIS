#!/usr/bin/env python3
"""Build the A/B delta markdown table for the perf-bench workflow summary.

Usage: ab_summary.py <fork.json> <reference.json>
Reads the JSON outputs of qgis-perf-bench.py and prints a markdown table of
fork-vs-reference deltas (medians). Never raises on missing files: the CI
summary step runs under `if: always()` and must stay informative.
"""

import json
import os
import sys


def main(argv: list[str]) -> int:
    if len(argv) != 3:
        print("usage: ab_summary.py <fork.json> <reference.json>", file=sys.stderr)
        return 2
    fork_path, ref_path = argv[1], argv[2]

    if not os.path.exists(fork_path):
        print("Fork benchmark did not complete — check the build+run logs.")
        return 0
    if not os.path.exists(ref_path):
        print("(Upstream reference run missing — no comparison available.)")
        return 0

    try:
        with open(fork_path) as fh:
            fork_rows = {row["name"]: row for row in json.load(fh)["rows"]}
        with open(ref_path) as fh:
            ref_rows = {row["name"]: row for row in json.load(fh)["rows"]}
    except (OSError, ValueError, KeyError) as exc:
        # the CI summary step runs under `if: always()` and must stay
        # informative even on truncated/corrupt JSON artifacts
        print(f"(Benchmark JSON unreadable: {exc} — no comparison available.)")
        return 0

    print("| Metric | Reference (s) | Fork (s) | n ref/fork | Delta (median) |")
    print("|---|---|---|---|---|")
    for name in ref_rows:
        ref = ref_rows[name]
        fork = fork_rows.get(name)
        if not fork or not ref.get("median_s") or not fork.get("median_s"):
            print(f"| {name} | {ref.get('median_s', '—')} | — | — | — |")
            continue
        delta = (fork["median_s"] - ref["median_s"]) / ref["median_s"] * 100.0
        # noise flag: delta between medians says little when the p10/p90
        # intervals overlap; an n=1 metric (render_first) has no intervals at
        # all and must never be read as a real regression/improvement
        flag = ""
        r10, r90, f10, f90 = (
            ref.get("p10_s"),
            ref.get("p90_s"),
            fork.get("p10_s"),
            fork.get("p90_s"),
        )
        if None in (r10, r90, f10, f90):
            flag = " ~ (n=1, no interval)"
        elif f10 <= r90 and r10 <= f90:
            flag = " ~"
        print(
            f"| {name} | {ref['median_s']:.4f} | {fork['median_s']:.4f} | "
            f"{ref.get('n', '—')}/{fork.get('n', '—')} | {delta:+.1f}%{flag} |"
        )
    print()
    print("~ = p10/p90 intervals overlap (within noise); n = samples per side.")

    # fork-only metrics (present in the fork run, absent from the reference
    # JSON) must stay visible — silently dropping them hides what was measured
    fork_only = sorted(name for name in fork_rows if name not in ref_rows)
    if fork_only:
        print()
        print("| Metric | Reference (s) | Fork (s) | n ref/fork | Delta |")
        print("|---|---|---|---|---|")
        for name in fork_only:
            fork = fork_rows[name]
            if fork.get("median_s"):
                print(
                    f"| {name} | — (not measured in reference) | {fork['median_s']:.4f} | "
                    f"—/{fork.get('n', '—')} | — |"
                )
    return 0


if __name__ == "__main__":
    sys.exit(main(sys.argv))
