"""Synthetic negative fixtures only: none represents a physical device or trace."""
import hashlib
import json
from pathlib import Path
import shutil
import sys
import tempfile
import unittest

sys.path.insert(0, str(Path(__file__).resolve().parents[1] / "scripts"))
from verify_bound_profiler_export import verify

SOURCE = "1" * 40


class BindingTests(unittest.TestCase):
    def setUp(self):
        tmp = tempfile.TemporaryDirectory()
        self.addCleanup(tmp.cleanup)
        self.directory = Path(tmp.name) / ("profiler-export-" + "2" * 32)
        self.directory.mkdir()
        self.csv = self.directory / "frames.csv"
        self.csv.write_bytes(b"frame,mode,cpu_ms\n4,editor,1.0\n5,editor,1.1\n")
        self.manifest = {
            "schema": 1, "pid": 42, "export_id": "2" * 32, "launch_id": "3" * 32,
            "source": SOURCE, "source_provenance": "compiled-checkout", "architecture": "x64",
            "csv_sha256": hashlib.sha256(self.csv.read_bytes()).hexdigest(),
            "samples": 2, "first_frame": 4, "last_frame": 5, "mode": "editor",
            "classification": "software", "requested_driver": "warp", "device_created": True,
            "fallback_attempted": False, "observed_adapter": "software"
        }
        self.write()

    def write(self):
        (self.directory / "manifest.json").write_text(json.dumps(self.manifest), encoding="utf-8")

    def test_matched_synthetic_warp(self):
        self.assertEqual(verify(self.directory, SOURCE, "x64", 42, expect_warp=True)[2], "software")

    def test_process_launch_source_architecture_must_match(self):
        for source, arch, pid, launch in ((SOURCE, "x64", 99, None), (SOURCE, "x64", 42, "4" * 32),
                                          ("5" * 40, "x64", 42, None), (SOURCE, "x86", 42, None)):
            with self.assertRaises(ValueError):
                verify(self.directory, source, arch, pid, launch)

    def test_mixed_directory_or_missing_seal_rejected(self):
        another = self.directory.with_name("profiler-export-" + "4" * 32)
        shutil.copytree(self.directory, another)
        with self.assertRaisesRegex(ValueError, "directory identity mismatch"):
            verify(another, SOURCE, "x64", 42)
        (self.directory / "manifest.json").unlink()
        with self.assertRaisesRegex(ValueError, "missing"):
            verify(self.directory, SOURCE, "x64", 42)

    def test_changed_csv_detected(self):
        self.csv.write_bytes(self.csv.read_bytes() + b"6,editor,1\n")
        with self.assertRaisesRegex(ValueError, "digest mismatch"):
            verify(self.directory, SOURCE, "x64", 42)

    def test_mode_and_frame_window_checked(self):
        self.manifest["last_frame"] = 6
        self.write()
        with self.assertRaisesRegex(ValueError, "interval mismatch"):
            verify(self.directory, SOURCE, "x64", 42)

    def test_warp_hardware_claim_rejected_and_unknown_not_warp_evidence(self):
        self.manifest["classification"] = "hardware"
        self.write()
        with self.assertRaisesRegex(ValueError, "contradiction"):
            verify(self.directory, SOURCE, "x64", 42)
        self.manifest.update(classification="unknown", observed_adapter="unknown")
        self.write()
        with self.assertRaisesRegex(ValueError, "not an observed forced-WARP"):
            verify(self.directory, SOURCE, "x64", 42, expect_warp=True)

    def test_unknown_build_is_not_verified(self):
        self.manifest.update(source=None, source_provenance="unverified")
        self.write()
        with self.assertRaisesRegex(ValueError, "checkout"):
            verify(self.directory, SOURCE, "x64", 42)


if __name__ == "__main__":
    unittest.main()
