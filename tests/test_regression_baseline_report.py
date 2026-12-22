import csv
import json
from pathlib import Path
import subprocess
import sys
import tempfile
import unittest

CLI = Path(__file__).resolve().parents[1] / "scripts" / "report_regression_baseline.py"
HEADER = "frame,mode,cpu_ms,update_ms,render_ms,ui_ms,present_ms,gpu_ms,fixed_steps,draws,indices,shadow_draws,culled,present_status,shadow_culled".split(",")


class RegressionReportTest(unittest.TestCase):
    def invoke(self, rows, *extra, arch="x64", provenance="fixture"):
        with tempfile.TemporaryDirectory() as work:
            path = Path(work) / "profiler.csv"
            with path.open("w", newline="", encoding="utf-8-sig") as stream:
                writer = csv.writer(stream)
                writer.writerow(HEADER)
                for frame, mode, cpu, gpu in rows:
                    writer.writerow([frame, mode, cpu, 1, 2, 1, 0, gpu, 0, 3, 9, 0, 0, 0, 0])
            return subprocess.run(
                [sys.executable, str(CLI), str(path), "--commit", "a" * 40,
                 "--arch", arch, "--provenance", provenance, "--scene", "fixture scene",
                 "--viewport", "1920x1080", *extra], text=True, capture_output=True, check=False)

    def test_stats_missing_gpu_and_x86_label(self):
        r = self.invoke([(i, "editor", i, "" if i % 2 else i / 2) for i in range(1, 21)], arch="x86")
        self.assertEqual(r.returncode, 0, r.stderr)
        report = json.loads(r.stdout)
        self.assertEqual((report["arch"], report["frame_samples"], report["provenance"]), ("x86", 20, "fixture"))
        self.assertEqual(report["cpu"]["p95_nearest_rank"], 19)
        self.assertEqual(report["gpu_render"]["missing"], 10)
        self.assertIsNone(report["memory"]["gpu"]["value"])

    def test_warp_missing_gpu_is_not_zero(self):
        r = self.invoke([(1, "play", 1, "")], provenance="warp")
        self.assertEqual(r.returncode, 0, r.stderr)
        self.assertIsNone(json.loads(r.stdout)["gpu_render"]["mean"])

    def test_physical_requires_adapter_and_counter_label(self):
        self.assertEqual(self.invoke([(1, "editor", 1, 1)], provenance="physical").returncode, 2)
        self.assertEqual(self.invoke([(1, "editor", 1, 1)], "--private-bytes", "0").returncode, 2)
        r = self.invoke([(1, "editor", 1, 1)], "--adapter", "fixture adapter driver 1",
                        "--private-counter", "fixture Private Bytes", "--private-bytes", "2048",
                        provenance="physical")
        self.assertEqual(r.returncode, 0, r.stderr)
        self.assertEqual(json.loads(r.stdout)["memory"]["process_private"]["value"], 2048)

    def test_rejects_bad_rows(self):
        for rows in ([], [(1, "editor", "NaN", "")], [(1, "editor", 1, "-1")],
                     [(1, "editor", 1, ""), (1, "editor", 2, "1")],
                     [(1, "editor", 1, ""), (2, "play", 2, "1")]):
            with self.subTest(rows=rows):
                self.assertEqual(self.invoke(rows).returncode, 2)


if __name__ == "__main__":
    unittest.main()
