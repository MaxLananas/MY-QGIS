#!/usr/bin/env python3
"""Assemble the final build-performance verdict from the per-scenario artifacts.

Usage: aggregate.py <artifacts-root> [--markdown OUT]
Expected layout (actions/download-artifact with pattern results-*):
  <root>/results-s1-cold/...          results-s2-warm/...  results-s3-incremental/...
  results-s4-dependency/...           results-linker-ab/...  results-s0-serial/...

Reads timings.txt (+ ninja_analysis.json) from each scenario, computes the
busy-core wall floors at 4/8/16/32 vCPU and emits explicit verdicts against
the 5-minute (full build) and 2-minute (incremental) targets.

--selftest builds a synthetic artifact tree with known numbers and asserts
the verdict logic end-to-end.
"""

import argparse
import json
import statistics
import re
import sys
from pathlib import Path


def read_timings(scen_dir: Path) -> dict:
    out = {}
    p = scen_dir / "timings.txt"
    if not p.exists():
        return out
    for line in p.read_text(errors="replace").splitlines():
        parts = line.split()
        if len(parts) == 2:
            try:
                out[parts[0]] = int(parts[1])
            except ValueError:
                out[parts[0]] = parts[1]
    return out


def read_ccache(scen_dir: Path, filename: str = "ccache_stats.txt") -> dict:
    """Parse `ccache -s` output saved under `filename`.

    ccache v4 format (relevant lines):
      Cacheable calls:       1685 / 1700 (99.12%)
        Hits:                1680 / 1685 (99.70%)
        Misses:                 5
      Cache size (GB):        4.2
    """
    out = {}
    p = scen_dir / filename
    if not p.exists():
        return out
    text = p.read_text(errors="replace")
    m = re.search(r"Hits:\s*(\d+)\s*/\s*(\d+)\s*\(([\d.]+)%\)", text)
    if m:
        out["hits"] = int(m.group(1))
        out["cacheable"] = int(m.group(2))
        out["hit_rate_pct"] = float(m.group(3))
        out["misses"] = out["cacheable"] - out["hits"]
    m2 = re.search(r"Cache size \(GB\):\s*([\d.]+)", text)
    if m2:
        out["cache_gb"] = float(m2.group(1))
    return out


def read_ccache_config(scen_dir: Path) -> dict:
    """Parse `ccache -p` output saved as ccache_config.txt ("key = value")."""
    out = {}
    p = scen_dir / "ccache_config.txt"
    if not p.exists():
        return out
    for line in p.read_text(errors="replace").splitlines():
        if "=" not in line:
            continue
        key, _, value = line.partition("=")
        out[key.strip()] = value.strip()
    return out


def fmt_ms(v) -> str:
    if isinstance(v, int):
        return f"{v / 1000:.0f} s" if v >= 90_000 else f"{v / 1000:.1f} s"
    return str(v)


def build_verdict(art_root: Path) -> str:
    cold = read_timings(art_root / "results-s1-cold")
    warm = read_timings(art_root / "results-s2-warm")
    incr = read_timings(art_root / "results-s3-incremental")
    dep = read_timings(art_root / "results-s4-dependency")
    links = read_timings(art_root / "results-linker-ab")

    lines = ["## 🏗 Build performance — verdict", "", "| Scenario | Time |", "|---|---|"]
    cb = cold.get("build_ms")
    if cold.get("configure_ms"):
        lines.append(f"| S1 cold configure | {fmt_ms(cold['configure_ms'])} |")
    if cb:
        lines.append(f"| S1 cold full build (4 vCPU) | {fmt_ms(cb)} |")
    wb = warm.get("warm_build_ms_1")
    wb2 = warm.get("warm_build_ms_2")
    warm_vals = sorted(x for x in (wb, wb2) if isinstance(x, int))
    if warm_vals:
        lo, hi = warm_vals[0], warm_vals[-1]
        lines.append(
            f"| S2 warm full build, fresh runner | {fmt_ms(lo)} … {fmt_ms(hi)} |"
        )
    if warm.get("warm_noop_ms"):
        lines.append(
            f"| S2 warm no-op (tree intact, nothing changed) | {fmt_ms(warm['warm_noop_ms'])} |"
        )
    for k in sorted(incr):
        # only timings are rendered — the S3 scenario also records
        # <tu>_steps (ninja edges) and <tu>_rebuild_verified markers that
        # must not appear as if they were durations
        if k.startswith("incr_") and k.endswith("_ms"):
            lines.append(f"| S3 {k[:-3]} | {fmt_ms(incr[k])} |")
    if dep.get("dep_total_ms"):
        rebuilt = dep.get("dep_objects_rebuilt")
        detail = f" ({rebuilt} objects rebuilt)" if isinstance(rebuilt, int) else ""
        lines.append(
            f"| S4 dependency-style (core header) | {fmt_ms(dep['dep_total_ms'])}{detail} |"
        )
    if links.get("link_bfd_ms"):
        lines.append(
            f"| Linker A/B: bfd full relink | {fmt_ms(links['link_bfd_ms'])} |"
        )
    if links.get("link_mold_ms"):
        lines.append(
            f"| Linker A/B: mold same objects | {fmt_ms(links['link_mold_ms'])} |"
        )
    if links.get("link_lld_ms"):
        lines.append(
            f"| Linker A/B: lld same objects | {fmt_ms(links['link_lld_ms'])} |"
        )
    if links.get("lld_unavailable"):
        lines.append("| Linker A/B: lld unavailable in image | — |")
    if links.get("lld_link_failed"):
        lines.append("| Linker A/B: lld link FAILED | see link_lld.log |")
    lines.append("")

    # ccache verification: a restored cache is only "efficient" if the hit
    # rate proves the objects were actually reused (user requirement P1)
    lines.append(
        "### ccache verification (per-scenario, stats zeroed before each timed build)"
    )
    lines.append("")
    lines.append(
        "| Scenario | Cacheable | Hits (reused) | Misses (recompiled) | Hit rate | Cache size |"
    )
    lines.append("|---|---|---|---|---|---|")
    for scen, label in (
        ("s1-cold", "S1 cold"),
        ("s2-warm", "S2 warm"),
        ("s3-incremental", "S3 incr"),
        ("s4-dependency", "S4 header"),
        ("linker-ab", "Linker A/B"),
        ("s0-serial", "S0 serial"),
    ):
        scen_dir = art_root / f"results-{scen}"
        st = read_ccache(scen_dir)
        if not st and scen == "linker-ab":
            # the linker A/B saves the bfd pass under its own name (the mold
            # pass has no compile misses by construction)
            st = read_ccache(scen_dir, "ccache_stats_bfd.txt")
        if st:
            lines.append(
                f"| {label} | {st['cacheable']} | {st['hits']} | {st['misses']} | "
                f"{st['hit_rate_pct']}% | {st.get('cache_gb', '?')} GB |"
            )
        else:
            if scen == "s0-serial":
                lines.append(
                    f"| {label} | — (no cache: the serial profile compiles from scratch by design) | — | — | — | — |"
                )
            else:
                lines.append(f"| {label} | (not captured) | — | — | — | — |")
    lines.append("")

    # S2 warm detail: the restored cache's own stats (producer side) and the
    # hit rate of EACH warm pass — the mystery "warm wall ≈ cold" can only be
    # resolved by these numbers, and the verdict REST is the readable channel
    s2dir = art_root / "results-s2-warm"
    sub = []
    for fname, lbl in (
        ("ccache_stats_restored.txt", "S2 restored (S1 producer stats)"),
        ("ccache_stats_run1.txt", "S2 pass 1"),
        ("ccache_stats_run2.txt", "S2 pass 2"),
    ):
        stx = read_ccache(s2dir, fname)
        if stx:
            sub.append(
                f"| {lbl} | {stx['cacheable']} | {stx['hits']} | {stx['misses']} | "
                f"{stx['hit_rate_pct']}% | {stx.get('cache_gb', '?')} GB |"
            )
    if sub:
        lines.append("S2 warm detail (restored producer stats + per-pass hit rates):")
        lines.append("")
        lines.append("| Pass | Cacheable | Hits | Misses | Hit rate | Cache size |")
        lines.append("|---|---|---|---|---|---|")
        lines.extend(sub)
        lines.append("")

    # config drift between producer (S1) and consumer (S2): a differing
    # hash_dir/sloppiness/compiler_check invalidates every cache entry
    cfg1 = read_ccache_config(art_root / "results-s1-cold")
    cfg2 = read_ccache_config(art_root / "results-s2-warm")
    if cfg1 and cfg2:
        keys = ("sloppiness", "hash_dir", "compiler_check", "cache_dir")
        diffs = [k for k in keys if cfg1.get(k) != cfg2.get(k)]
        if diffs:
            detail = "; ".join(f"{k}: '{cfg1.get(k)}' → '{cfg2.get(k)}'" for k in diffs)
            lines.append(
                f"**⚠️ ccache config drift S1→S2: {', '.join(diffs)}** ({detail})."
            )
        else:
            lines.append(
                "**ccache config drift S1→S2: NONE** (sloppiness/hash_dir/compiler_check/cache_dir identical)."
            )
        lines.append("")

    try:
        na = json.loads(
            (art_root / "results-s1-cold" / "ninja_analysis.json").read_text()
        )
        busy = na.get("busy_ms", 0)
        max_edge = na.get("max_ms", 0)
        lines.append(
            f"**Cold build busy core-seconds: {busy / 1000:.0f}** (sum over all ninja edges)."
        )
        lines.append("Wall-time floor = busy / cores, ignoring serial gaps:")
        for c in (4, 8, 16, 32, 64, 128):
            lines.append(f"- {c} vCPU → ≥ {busy / 1000 / c / 60:.1f} min")
        if cb:
            lines.append(
                f"- Measured cold wall on 4 vCPU: {cb / 1000 / 60:.1f} min "
                f"(efficiency busy/wall = {na.get('efficiency')})"
            )
        lines.append(
            f"- Critical-path lower bound (slowest single edge): {max_edge} ms — "
            f"no core count beats the serial chain inside it."
        )
        lines.append(f"- Edges total: {na.get('edges', 0)}")
        lines.append("")
    except (OSError, ValueError):
        lines.append("(cold ninja analysis unavailable)")
        lines.append("")
        busy = None

    s0_dir = art_root / "results-s0-serial"
    if (s0_dir / "ninja_analysis.json").exists():
        try:
            s0 = json.loads((s0_dir / "ninja_analysis.json").read_text())
            lines.append(
                f"**S0 serial qgis_core profile** (busy {s0.get('busy_ms', 0) / 1000:.0f} s):"
            )
            for i, t in enumerate(s0.get("top", [])[:10], 1):
                # commands are arbitrary shell text: cap length and neutralize
                # backticks exactly like analyze_ninja_log.py's markdown writer
                cmd = (t["cmd"][:160].replace("`", "'")) if t["cmd"] else "(n/a)"
                lines.append(f"{i}. {t['ms']} ms `{cmd}`")
            lines.append("")
        except ValueError:
            pass

    five_ok = isinstance(cb, int) and cb < 300_000
    lines.append(
        f"**Verdict (full build ≤ 5 min): {'MEETS' if five_ok else 'CANNOT MEET'} on 4 vCPU**"
        + (
            ""
            if five_ok
            else " — the busy-core floor proves the hardware bound; see the vCPU table above."
        )
    )
    incr_vals = [
        v
        for k, v in incr.items()
        if k.startswith("incr_") and k.endswith("_ms") and isinstance(v, int)
    ]
    if incr_vals:
        # the bar is judged on the MEDIAN, not the best: a lucky fastest TU
        # must not declare the target met when typical rebuilds miss it
        med = statistics.median(incr_vals)
        best = min(incr_vals)
        lines.append(
            f"**Verdict (incremental ≤ 2 min): {'MEETS' if med < 120_000 else 'CANNOT MEET'}** "
            f"(median {fmt_ms(int(med))}, best {fmt_ms(best)})."
        )
    return "\n".join(lines)


def selftest(tmp: Path) -> None:
    def mk(scen, pairs):
        d = tmp / f"results-{scen}"
        d.mkdir(parents=True)
        d.joinpath("timings.txt").write_text("".join(f"{k} {v}\n" for k, v in pairs))

    mk("s1-cold", [("configure_ms", 30_000), ("build_ms", 2_400_000)])
    mk(
        "s2-warm",
        [
            ("warm_build_ms_1", 260_000),
            ("warm_build_ms_2", 250_000),
            ("warm_noop_ms", 7_000),
        ],
    )
    mk(
        "s3-incremental",
        [
            ("incr_qgisapp_cpp_ms", 95_000),
            ("incr_qgswelcomescreen_cpp_ms", 88_000),
            ("incr_qgisapp_cpp_steps", 3),
            ("incr_qgisapp_cpp_rebuild_verified", 1),
        ],
    )
    mk("s4-dependency", [("dep_total_ms", 2_100_000), ("dep_objects_rebuilt", 1543)])
    mk(
        "linker-ab",
        [("link_bfd_ms", 600_000), ("link_mold_ms", 240_000), ("link_lld_ms", 130_000)],
    )
    tmp.joinpath("results-s2-warm", "ccache_stats.txt").write_text(
        "Cacheable calls:  1685 / 1700 (99.12%)\n"
        "  Hits:            1680 / 1685 (99.70%)\n"
        "  Misses:             5\n"
        "Cache size (GB):     4.2\n"
    )
    d = tmp / "results-s1-cold"
    d.joinpath("ninja_analysis.json").write_text(
        json.dumps(
            {"busy_ms": 1_800_000, "edges": 1685, "efficiency": 3.4, "max_ms": 42_000}
        )
    )
    # S2 detail: producer stats as restored + per-pass hit rates + config
    (tmp / "results-s2-warm" / "ccache_stats_restored.txt").write_text(
        "Cacheable calls:  1700 / 1700 (100%)\n"
        "  Hits:               0 / 1700 (0.00%)\n"
        "  Misses:          1700\n"
        "Cache size (GB):     4.9\n"
    )
    (tmp / "results-s2-warm" / "ccache_stats_run1.txt").write_text(
        "Cacheable calls:  1685 / 1690 (99.70%)\n"
        "  Hits:            1684 / 1685 (99.94%)\n"
        "  Misses:             1\n"
        "Cache size (GB):     4.9\n"
    )
    (tmp / "results-s2-warm" / "ccache_stats_run2.txt").write_text(
        "Cacheable calls:  1690 / 1690 (100%)\n"
        "  Hits:            1690 / 1690 (100%)\n"
        "  Misses:             0\n"
        "Cache size (GB):     4.9\n"
    )
    for scen in ("results-s1-cold", "results-s2-warm"):
        (tmp / scen / "ccache_config.txt").write_text(
            "cache_dir = /root/.ccache\n"
            "sloppiness = pch_defines,time_macros,include_file_mtime,include_file_ctime\n"
            "hash_dir = false\n"
            "compiler_check = content\n"
        )
    s0 = tmp / "results-s0-serial"
    s0.mkdir()
    s0.joinpath("ninja_analysis.json").write_text(
        json.dumps(
            {
                "busy_ms": 900_000,
                "top": [
                    {"ms": 42_000, "phase": "compile", "cmd": "g++ -c unity_5.cpp"}
                ],
            }
        )
    )
    v = build_verdict(tmp)
    assert "S1 cold full build (4 vCPU) | 2400 s" in v
    assert "S1 cold configure | 30.0 s" in v
    assert "CANNOT MEET" in v  # 2400 s > 300 s
    assert "MEETS** (median 92 s, best 88.0 s)" in v
    assert "_steps" not in v  # non-timing S3 markers must not render as rows
    assert "(best 88.0 s)" in v  # steps/verified markers must not win "best"
    assert "unity_5.cpp" in v
    assert "32 vCPU → ≥ 0.9 min" in v  # 1_800_000 ms / 32 cores = 56 s
    assert "64 vCPU → ≥ 0.5 min" in v
    assert (
        "| S2 warm | 1685 | 1680 | 5 | 99.7% | 4.2 GB |" in v
    )  # P1 verification table
    assert "| S2 pass 1 | 1685 | 1684 | 1 | 99.94% | 4.9 GB |" in v
    assert "| S2 warm no-op (tree intact, nothing changed) | 7.0 s |" in v
    assert "| Linker A/B: lld same objects | 130 s |" in v
    assert "1543 objects rebuilt" in v
    assert "S2 restored (S1 producer stats)" in v
    assert "ccache config drift S1→S2: NONE" in v
    assert "128 vCPU → ≥ 0.2 min" in v
    assert "Critical-path lower bound (slowest single edge): 42000 ms" in v


def main(argv) -> int:
    ap = argparse.ArgumentParser()
    ap.add_argument("artifacts", nargs="?", help="artifacts root dir")
    ap.add_argument("--markdown", dest="md_out")
    ap.add_argument("--selftest", action="store_true")
    args = ap.parse_args(argv)
    if args.selftest:
        import tempfile

        with tempfile.TemporaryDirectory() as td:
            selftest(Path(td))
        print("selftest OK")
        return 0
    if not args.artifacts:
        print("error: artifacts root required (or --selftest)", file=sys.stderr)
        return 2
    verdict = build_verdict(Path(args.artifacts))
    print(verdict)
    if args.md_out:
        Path(args.md_out).write_text(verdict)
    return 0


if __name__ == "__main__":
    sys.exit(main(sys.argv[1:]))
