#!/usr/bin/env python3
"""Publish bounded compiler/dependency diagnostics, preserving errors before tails."""

import argparse
import os
import re
import sys
from collections import deque
from pathlib import Path

# GCC/Clang, MSVC/link.exe, CMake, Ninja and vcpkg use different error formats.
ERROR = re.compile(
    r"\berror(?:\s+[A-Z]+\d+)?\s*:|\bfatal error\b|\bCMake Error\b"
    r"|undefined reference|\bkilled\b|no space left|\bBUILD_FAILED\b"
    r"|^FAILED:|\bfailed to\b",
    re.I,
)
MARKER = "\n[diagnostic truncated]\n"


def truncate(text: str, limit: int, *, keep_tail: bool = False) -> str:
    """Bound UTF-8 bytes without splitting a multibyte character."""
    encoded = text.encode("utf-8")
    if len(encoded) <= limit:
        return text
    marker = MARKER.encode("utf-8")[:limit]
    budget = limit - len(marker)
    if keep_tail:
        content = encoded[-budget:] if budget else b""
        return marker.decode("utf-8") + content.decode("utf-8", errors="ignore")
    return encoded[:budget].decode("utf-8", errors="ignore") + marker.decode("utf-8")


def log_sections(path: Path) -> tuple[str, str]:
    """Stream a log, retaining error context and only a small rolling tail."""
    errors: list[str] = []
    tail: deque[str] = deque(maxlen=150)
    context = 0
    secrets = [
        os.environ[key]
        for key in ("GH_TOKEN", "GITHUB_TOKEN", "NUGET_TOKEN")
        if os.environ.get(key)
    ]
    try:
        with path.open(encoding="utf-8", errors="replace") as stream:
            for line in stream:
                for secret in secrets:
                    line = line.replace(secret, "[REDACTED]")
                match = ERROR.search(line)
                tail.append(truncate(line, 2000, keep_tail=True))
                if match:
                    # Match BEFORE truncation: a native error can follow a long path.
                    if match.start() > 500:
                        line = "..." + line[match.start() - 120 :]
                    context = 3
                elif context:
                    context -= 1
                else:
                    continue
                if len(errors) < 300:
                    errors.append(truncate(line, 2000))
    except OSError as exc:
        return f"Compile log unavailable: {exc}\n", ""
    return "".join(errors) or "(no error lines matched)\n", "".join(tail)


def diagnoses(paths: list[Path]) -> str:
    """Keep every log represented, with a total Checks summary below 60 KB."""
    paths = list(dict.fromkeys(paths))[:20]
    if not paths:
        return "No build logs found.\n"
    errors = []
    tails = []
    for path in paths:
        error, tail = log_sections(path)
        header = "\n=== " + truncate(str(path), 500) + " ===\n"
        # Each budget includes its header; no final slice can discard the errors.
        errors.append(truncate(header + error, 40000 // len(paths)))
        tails.append(
            header
            + truncate(
                tail, 18000 // len(paths) - len(header.encode("utf-8")), keep_tail=True
            )
        )
    return (
        "=== compiler errors ===\n"
        + "".join(errors)
        + "\n=== end of compile output ===\n"
        + "".join(tails)
    )


def diagnosis(path: Path) -> str:
    """Summarize one log (also used by the Linux Docker builds)."""
    return diagnoses([path])


def dependency_logs(root: Path) -> list[Path]:
    """Include the newest vcpkg port logs, including nested MSVC/CMake errors."""
    if not root.is_dir():
        return []
    logs = root.rglob("*.log")
    return sorted(logs, key=lambda path: path.stat().st_mtime, reverse=True)[:12]


def main() -> None:
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("logs", nargs="+", type=Path)
    parser.add_argument("--dependency-root", type=Path)
    args = parser.parse_args()
    paths = args.logs
    if args.dependency_root:
        paths += dependency_logs(args.dependency_root)
    sys.stdout.buffer.write(diagnoses(paths).encode("utf-8"))


if __name__ == "__main__":
    main()
