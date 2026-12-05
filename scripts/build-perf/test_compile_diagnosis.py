#!/usr/bin/env python3
"""Regression tests for Checks API compile diagnostics (no QGIS build required)."""

import os
import subprocess
import sys
import tempfile
import unittest
from pathlib import Path
from unittest.mock import patch

from compile_diagnosis import dependency_logs, diagnoses, diagnosis, truncate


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

    def test_native_windows_errors_and_context(self):
        for message in (
            "file.cpp(10): error C2065: undeclared identifier",
            "LINK : fatal error LNK1104: cannot open file",
            "CMake Error at scripts/build.cmake:10 (message):",
            "error: building qtactiveqt:x64-windows-release failed with: BUILD_FAILED",
            "FAILED: CMakeFiles/test.obj",
        ):
            with self.subTest(message=message):
                summary = self.summarize(
                    message + "\nROOT CAUSE DETAILS\n" + "building\n" * 200
                )
                errors = summary.split("=== end of compile output ===")[0]
                self.assertIn(message, errors)
                self.assertIn("ROOT CAUSE DETAILS", errors)

    def test_error_after_long_path_is_not_lost(self):
        summary = self.summarize(
            "x" * 5000 + ": error C2065: ROOT_CAUSE\n" + "ok\n" * 200
        )
        errors = summary.split("=== end of compile output ===")[0]
        self.assertIn("error C2065: ROOT_CAUSE", errors)

    def test_tail_preserves_final_lines(self):
        summary = self.summarize(
            ("verbose " + "x" * 5000 + "\n") * 200 + "FINAL STATUS\n"
        )
        self.assertTrue(summary.endswith("FINAL STATUS\n"))

    def test_many_logs_keep_errors_before_tails(self):
        with tempfile.TemporaryDirectory() as directory:
            paths = []
            for index in range(20):
                path = Path(directory) / f"compile-{index}.log"
                path.write_text(
                    f"error C2065: CAUSE_{index}\n"
                    + ("verbose " + "é" * 5000 + "\n") * 151
                    + f"FINAL_{index}\n",
                    encoding="utf-8",
                )
                paths.append(path)
            summary = diagnoses(paths)
        self.assertLess(len(summary.encode("utf-8")), 60000)
        errors, tails = summary.split("=== end of compile output ===")
        for index in range(20):
            self.assertIn(f"CAUSE_{index}\n", errors)
        for index in range(20):
            self.assertIn(f"FINAL_{index}\n", tails)

    def test_redacts_tokens_before_truncating(self):
        with patch.dict(os.environ, {"GH_TOKEN": "example-private-token-for-test"}):
            summary = self.summarize("error: example-private-token-for-test invalid\n")
        self.assertNotIn("example-private-token-for-test", summary)
        self.assertIn("[REDACTED]", summary)

    def test_dependency_logs_are_recent_and_bounded(self):
        with tempfile.TemporaryDirectory() as directory:
            root = Path(directory)
            self.assertEqual(dependency_logs(root / "missing"), [])
            port = root / "qtactiveqt"
            port.mkdir()
            for index in range(15):
                path = port / f"build-{index}.log"
                path.write_text("error: failed\n", encoding="utf-8")
                os.utime(path, (index + 1, index + 1))
            logs = dependency_logs(root)
            self.assertEqual(len(logs), 12)
            self.assertEqual(logs[0].name, "build-14.log")
            self.assertEqual(logs[-1].name, "build-3.log")

    def test_cli_accepts_multiple_logs(self):
        with tempfile.TemporaryDirectory() as directory:
            root = Path(directory)
            configure = root / "configure.log"
            configure.write_text(
                "CMake Error at build.cmake:1: FAILED_CONFIG\n", encoding="utf-8"
            )
            port = root / "buildtrees" / "qtactiveqt"
            port.mkdir(parents=True)
            (port / "native.log").write_text(
                "error C2065: FAILED_NATIVE\n", encoding="utf-8"
            )
            result = subprocess.run(
                [
                    sys.executable,
                    str(Path(__file__).with_name("compile_diagnosis.py")),
                    str(configure),
                    str(root / "missing.log"),
                    "--dependency-root",
                    str(root / "buildtrees"),
                ],
                capture_output=True,
                check=True,
            )
            summary = result.stdout.decode("utf-8")
            self.assertIn("FAILED_CONFIG", summary)
            self.assertIn("FAILED_NATIVE", summary)
            self.assertIn("Compile log unavailable", summary)

    def test_tiny_truncation_budgets(self):
        for limit in (0, 1, 10, 22, 23):
            for keep_tail in (False, True):
                with self.subTest(limit=limit, keep_tail=keep_tail):
                    result = truncate("é" * 100, limit, keep_tail=keep_tail)
                    self.assertLessEqual(len(result.encode("utf-8")), limit)


if __name__ == "__main__":
    unittest.main()
