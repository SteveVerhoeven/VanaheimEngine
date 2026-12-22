"""Synthetic fixtures only. Actual DX11 captures are checked separately in CI."""
import importlib.util
from pathlib import Path
import struct
import tempfile
import unittest

spec = importlib.util.spec_from_file_location("capture", Path(__file__).parents[1] / "scripts" / "check_vanir_capture_acceptance.py")
capture = importlib.util.module_from_spec(spec)
spec.loader.exec_module(capture)


class CaptureFixtures(unittest.TestCase):
    def setUp(self):
        tmp = tempfile.TemporaryDirectory()
        self.addCleanup(tmp.cleanup)
        self.root = Path(tmp.name)

    def test_still_layout_and_color(self):
        bmp = bytearray(54 + 640 * 360 * 4)
        bmp[:2] = b"BM"
        struct.pack_into("<I", bmp, 2, len(bmp))
        struct.pack_into("<I", bmp, 10, 54)
        struct.pack_into("<IiiHHI", bmp, 14, 40, 640, -360, 1, 32, 0)
        still = self.root / "synthetic.bmp"
        still.write_bytes(bmp)
        with self.assertRaisesRegex(ValueError, "no rendered color"):
            capture.check_still(still)
        bmp[54] = 100
        still.write_bytes(bmp)
        self.assertEqual(capture.check_still(still)["width"], 640)
        struct.pack_into("<i", bmp, 18, 320)
        still.write_bytes(bmp)
        with self.assertRaisesRegex(ValueError, "dimensions"):
            capture.check_still(still)

    def test_trace_accepts_moving_frames_and_honest_repeat(self):
        path = self.root / "synthetic.csv"
        path.write_text("frame,output_ms,source_elapsed_ms,repeated\n0,0,10,0\n1,100,10,1\n2,200,215,0\n")
        self.assertEqual(capture.check_trace(path, ["a", "a", "b"]), {"frames": 3, "distinct_frames": 2})
        with self.assertRaisesRegex(ValueError, "inconsistent"):
            capture.check_trace(path, ["a", "b", "c"])
        with self.assertRaisesRegex(ValueError, "no changing"):
            capture.check_trace(path, ["a", "a", "a"])
        with self.assertRaisesRegex(ValueError, "count mismatch"):
            capture.check_trace(path, ["a", "b"])

    def test_trace_rejects_reversed_clock_and_off_rate(self):
        path = self.root / "synthetic.csv"
        for row in ("1,99,200,0", "1,100,9,0"):
            path.write_text("frame,output_ms,source_elapsed_ms,repeated\n0,0,10,0\n" + row + "\n")
            with self.assertRaisesRegex(ValueError, "Invalid frame"):
                capture.check_trace(path, ["a", "b"])


if __name__ == "__main__":
    unittest.main()
