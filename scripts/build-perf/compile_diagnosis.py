#!/usr/bin/env python3
"""Produce a UTF-8 compile diagnostic bounded below the Checks API size limit."""

import re
import sys
from collections import deque
from pathlib import Path

ERROR = re.compile(
    r"error: |fatal error|undefined reference|killed|no space left", re.I
)


def truncate(text: str, limit: int) -> str:
    """Bound UTF-8 bytes without splitting a multibyte character."""
    encoded = text.encode("utf-8")
    if len(encoded) <= limit:
        return text
    return (
        encoded[: limit - 32].decode("utf-8", errors="ignore")
        + "\n[diagnostic truncated]\n"
    )


def diagnosis(path: Path) -> str:
    errors: list[str] = []
    tail: deque[str] = deque(maxlen=150)
    try:
        with path.open(encoding="utf-8", errors="replace") as stream:
            for line in stream:
                line = truncate(line, 2000)
                tail.append(line)
                if len(errors) < 300 and ERROR.search(line):
                    errors.append(line)
    except OSError as exc:
        return f"Compile log unavailable: {exc}\n"
    return (
        "=== compiler errors ===\n"
        + truncate("".join(errors) or "(no error lines matched)\n", 40000)
        + "\n=== end of compile output ===\n"
        + truncate("".join(tail), 19000)
    )


if __name__ == "__main__":
    sys.stdout.buffer.write(diagnosis(Path(sys.argv[1])).encode("utf-8"))
