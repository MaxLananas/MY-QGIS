#!/usr/bin/env python3
"""Regression tests for Checks API compile diagnostics (no QGIS build required)."""

import tempfile
import unittest
from pathlib import Path

from compile_diagnosis import diagnosis, truncate


class CompileDiagnosisTest(unittest.TestCase):
    def summarize(self, text: str) -> str:
        with tempfile.TemporaryDirectory() as directory:
            log = Path(directory) / "compile.log"
            log.write_text(text, encoding="utf-8")
            return diagnosis(log)

    def test_preserves_error_before_tail(self):
        summary = self.summarize(
            "source.cpp:7: error: incomplete type\n" + "building\n" * 200
        )
        self.assertIn("source.cpp:7: error: incomplete type", summary)
        self.assertIn("=== end of compile output ===", summary)

    def test_large_unicode_log_is_bounded(self):
        summary = self.summarize(("error: " + "é" * 100000 + "\n") * 310)
        self.assertLess(len(summary.encode("utf-8")), 60000)
        self.assertIn("[diagnostic truncated]", summary)
        self.assertNotIn("\ufffd", summary)

    def test_missing_log(self):
        with tempfile.TemporaryDirectory() as directory:
            self.assertIn(
                "Compile log unavailable", diagnosis(Path(directory) / "missing")
            )

    def test_non_compiler_failures(self):
        summary = self.summarize(
            "ld: undefined reference to symbol\nKilled\nNo space left on device\n"
        )
        errors = summary.split("=== end of compile output ===")[0]
        self.assertIn("undefined reference", errors)
        self.assertIn("Killed", errors)
        self.assertIn("No space left", errors)

    def test_utf8_boundary(self):
        self.assertLessEqual(len(truncate("é" * 100, 101).encode("utf-8")), 101)


if __name__ == "__main__":
    unittest.main()
