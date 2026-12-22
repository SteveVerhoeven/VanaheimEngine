"""Exercise the same asset-packer CLI used by Windows distribution builds."""
import json
from pathlib import Path
import subprocess
import sys
import tempfile
import unittest

PACKER = Path(__file__).resolve().parents[1] / "scripts" / "pack_coldwatch.py"
MODEL = "Game/Assets/Characters/SignalKeeper.gltf"
FONT = "VanaheimEngine/Resources/Fonts/Roboto/Roboto-Regular.ttf"
MESH_SHADER = "VanaheimEngine/Resources/Shaders/PosCol3D_MeshTest.fx"
TONEMAP = "VanaheimEngine/Resources/Shaders/ToneMap.fx"


class PackPreflightTests(unittest.TestCase):
    def setUp(self):
        temporary = tempfile.TemporaryDirectory()
        self.addCleanup(temporary.cleanup)
        self.root = Path(temporary.name) / "assets"
        self.pack = Path(temporary.name) / "Coldwatch.pak"
        self.manifest = Path(temporary.name) / "assets.json"
        self.write(MODEL, b'{"buffers": [{"uri": "data:application/octet-stream;base64,AA=="}]}')
        for path in (FONT, MESH_SHADER, TONEMAP):
            self.write(path, b"nonempty fixture")

    def write(self, name, data):
        path = self.root / name
        path.parent.mkdir(parents=True, exist_ok=True)
        path.write_bytes(data)

    def cli(self):
        return subprocess.run(
            [sys.executable, str(PACKER), str(self.pack), "--root", str(self.root),
             "--manifest", str(self.manifest)],
            capture_output=True, text=True, check=False,
        )

    def assert_rejection(self, *expected):
        result = self.cli()
        self.assertNotEqual(result.returncode, 0)
        self.assertNotIn("Traceback", result.stderr)
        for message in expected:
            self.assertIn(message, result.stderr)

    def test_valid_inputs_keep_the_same_format_and_are_deterministic(self):
        run = self.cli()
        self.assertEqual(run.returncode, 0, run.stderr)
        package = self.pack.read_bytes()
        manifest = self.manifest.read_bytes()
        self.assertEqual(package[:8], b"VANPAK01")
        self.assertEqual(
            [entry["path"] for entry in json.loads(manifest)["assets"]],
            sorted((MODEL, FONT, MESH_SHADER, TONEMAP)),
        )
        self.assertEqual(self.cli().returncode, 0)
        self.assertEqual(self.pack.read_bytes(), package)
        self.assertEqual(self.manifest.read_bytes(), manifest)

    def test_lists_all_bad_assets_and_preserves_a_previous_package(self):
        self.assertEqual(self.cli().returncode, 0)
        previous = (self.pack.read_bytes(), self.manifest.read_bytes())
        (self.root / FONT).unlink()
        (self.root / TONEMAP).unlink()
        self.write(MESH_SHADER, b"")
        self.assert_rejection(FONT + ": required file is missing",
                              TONEMAP + ": required file is missing",
                              MESH_SHADER + ": asset must be nonempty")
        self.assertEqual((self.pack.read_bytes(), self.manifest.read_bytes()), previous)

    def test_rejects_external_model_dependencies_without_output(self):
        self.write(MODEL, b'{"buffers": [{"uri": "missing.bin"}]}')
        self.assert_rejection(MODEL + ": glTF must have embedded buffers")
        self.assertFalse(self.pack.exists())
        self.assertFalse(self.manifest.exists())

    def test_malformed_model_is_reported_by_name(self):
        self.write(MODEL, b'{"buffers": [null]}')
        self.assert_rejection(MODEL + ": glTF must have embedded buffers")


if __name__ == "__main__":
    unittest.main()
