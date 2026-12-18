"""Regression tests for the benchmark CLI without QEMU or game assets."""

import contextlib
import io
import json
from pathlib import Path
import sys
import tempfile
import unittest
from unittest.mock import patch

import bench


class BenchmarkExitTest(unittest.TestCase):
    def run_bench(self, trace, exit_status=0, capture_audio=False):
        with tempfile.TemporaryDirectory() as temp:
            root = Path(temp)
            games = root / "games"
            games.mkdir()
            for fixture in (games / "fixture.gba", root / "Flip.img",
                            root / "trace.so", root / "zImage"):
                fixture.write_bytes(b"fixture")
            report = root / "report"
            argv = ["bench.py", "--image", str(root / "Flip.img"), "--kernel", str(root),
                    "--trace", str(root / "trace.so"), "--game-dir", str(games),
                    "--rom", "fixture.gba", "--core", "gpsp", "--report", str(report)]
            if capture_audio:
                argv.append("--audio")

            def boot(command, console, timeout):
                console.write_text("FLIPVM_GAME_START guest_s=1.0\n"
                                   f"FLIPVM_GAME_END status={exit_status} guest_s=2.0\n")
                for name in ("retroarch.log", "memory.log"):
                    (console.parent / name).touch()
                (console.parent / "memory.log").write_text(
                    "1.1 Pss:=1024 CpuTicks=10\n1.2 Pss:=2048 CpuTicks=25\n")
                if trace is not None:
                    (console.parent / "frames.csv").write_text(trace)
                return 1.0

            stderr = io.StringIO()
            with (patch.object(sys, "argv", argv), patch.object(bench, "boot", boot),
                  patch.object(bench, "system_partition"), patch.object(bench.shutil, "which", str),
                  patch.object(bench.sp, "run"), patch.object(bench.sp, "check_output",
                                                            return_value="QEMU fixture\n"),
                  contextlib.redirect_stdout(io.StringIO()), contextlib.redirect_stderr(stderr)):
                code = bench.main()
            return code, json.loads((report / "report.json").read_text()), stderr.getvalue()

    def test_invalid_trace_fails_even_when_retroarch_exits_zero(self):
        for rows in (None, "", "1,100\n", "1,100\n2,100\n", "1,200\n2,100\n",
                     "1,100\n2,200\n3,150\n", "1,100\n2,200"):
            with self.subTest(rows=rows):
                trace = None if rows is None else "frame,guest_monotonic_ns\n" + rows
                code, report, error = self.run_bench(trace)
                self.assertEqual(code, 1)
                self.assertEqual(report["exit_status"], 0)
                self.assertEqual(report["swap_configured_mib"], 256)
                self.assertFalse(report["sdl_trace_valid"])
                self.assertFalse(report["audio_capture_enabled"])
                self.assertIsNone(report["presentation_p99_ms"])
                self.assertIn("Invalid benchmark", error)

    def test_valid_trace_does_not_mask_retroarch_failure(self):
        trace = "frame,guest_monotonic_ns\n1,100\n2,16700100\n"
        for exit_status in (0, 137):
            with self.subTest(exit_status=exit_status):
                code, report, error = self.run_bench(trace, exit_status, capture_audio=True)
                self.assertEqual(code, int(exit_status != 0))
                self.assertEqual(report["exit_status"], exit_status)
                self.assertTrue(report["sdl_trace_valid"])
                self.assertTrue(report["audio_capture_enabled"])
                self.assertEqual(report["presentation_p99_ms"], 16.7)
                self.assertEqual(report["peak_process_pss_kib"], 2048)
                self.assertEqual(report["sampled_cpu_ticks"], 25)
                self.assertEqual(error, "")


if __name__ == "__main__":
    unittest.main()
