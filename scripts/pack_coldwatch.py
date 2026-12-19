"""Build the deterministic Signal 07 runtime pack from an explicit dependency list."""
import argparse
import json
from pathlib import Path
import struct
import tempfile
import zlib

FILES = (
    "Game/Assets/Characters/SignalKeeper.gltf",
    "VanaheimEngine/Resources/Fonts/Roboto/Roboto-Regular.ttf",
    "VanaheimEngine/Resources/Shaders/PosCol3D_MeshTest.fx",
    "VanaheimEngine/Resources/Shaders/ToneMap.fx",
)


def build(root, destination):
    root = root.resolve(strict=True)
    records = []
    output = bytearray(struct.pack("<8sI", b"VANPAK01", len(FILES)))
    for name in sorted(FILES):
        source = (root / name).resolve(strict=True)
        if root not in source.parents or not source.is_file():
            raise ValueError(f"Invalid source {name}")
        if not 0 < source.stat().st_size <= 32 * 1024 * 1024:
            raise ValueError(f"Empty or oversized asset {name}")
        payload = source.read_bytes()
        if name.endswith(".gltf"):
            model = json.loads(payload)
            buffers = model.get("buffers", [])
            if (not buffers or model.get("images") or
                    any(not b.get("uri", "").startswith("data:") for b in buffers)):
                raise ValueError("The station rig must have self-contained buffers and no external images")
        key = name.encode("ascii")
        check = zlib.crc32(payload, zlib.crc32(key))
        output.extend(struct.pack("<III", len(key), len(payload), check))
        output.extend(key)
        output.extend(payload)
        records.append(dict(path=name, bytes=len(payload), crc32=f"{check:08x}"))
    if len(output) > 64 * 1024 * 1024:
        raise ValueError("Runtime asset pack exceeds 64 MiB")
    destination.parent.mkdir(parents=True, exist_ok=True)
    with tempfile.TemporaryDirectory(dir=destination.parent) as tmp:
        staged = Path(tmp) / "pack"
        staged.write_bytes(output)
        staged.replace(destination)
    return dict(format="VANPAK01", bytes=len(output), assets=records)


if __name__ == "__main__":
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("output", type=Path)
    parser.add_argument("--root", type=Path, default=Path(__file__).resolve().parents[1])
    parser.add_argument("--manifest", type=Path)
    args = parser.parse_args()
    report = json.dumps(build(args.root, args.output), indent=2) + "\n"
    if args.manifest:
        args.manifest.write_text(report, encoding="utf-8")
    print(report, end="")
