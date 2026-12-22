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


def require_assets(root):
    """Report all missing or unusable inputs before touching any outputs."""
    assets = []
    errors = []

    def report(name, issue, next_step):
        errors.append(f"{name}: {issue}. Next: {next_step}")
    for name in sorted(FILES):
        try:
            source = (root / name).resolve(strict=True)
            if root not in source.parents or not source.is_file():
                report(name, "not a regular file inside the asset root",
                       "restore the original file under the checkout; do not link outside it")
                continue
            if not 0 < source.stat().st_size <= 32 * 1024 * 1024:
                report(name, "asset must be nonempty and at most 32 MiB",
                       "restore a nonempty copy or re-export it below the size limit")
                continue
            payload = source.read_bytes()
            if not 0 < len(payload) <= 32 * 1024 * 1024:
                report(name, "asset size changed while reading",
                       "finish editing or syncing this file, then retry")
                continue
            if name.endswith(".gltf"):
                model = json.loads(payload)
                buffers = model.get("buffers") if isinstance(model, dict) else None
                if (not isinstance(buffers, list) or not buffers or model.get("images") or
                        any(not isinstance(b, dict) or not isinstance(b.get("uri"), str)
                            or not b["uri"].startswith("data:") for b in buffers)):
                    report(name, "glTF must have embedded buffers and no external images",
                           "re-export the model with embedded buffers and without images")
                    continue
            assets.append((name, payload))
        except FileNotFoundError:
            report(name, "required file is missing",
                   "restore it from the checkout or your source asset, then retry")
        except (ValueError, RecursionError):
            # Never include parser details or asset contents in copied build logs.
            report(name, "glTF could not be read as JSON",
                   "re-export the model as a valid glTF JSON file")
        except (OSError, RuntimeError):
            # OS and symlink exceptions may contain absolute local paths.
            report(name, "required file could not be opened",
                   "check it is a readable local file inside the checkout, then retry")
    if errors:
        raise ValueError("Runtime asset validation failed:\n  - " + "\n  - ".join(errors))
    return assets


def build(root, destination):
    try:
        root = root.resolve(strict=True)
        if not root.is_dir():
            raise ValueError("Asset root is not a directory. Next: use the checkout directory as --root")
    except (OSError, RuntimeError):
        raise ValueError("Asset root could not be opened. Next: check --root points to a readable checkout") from None
    assets = require_assets(root)
    records = []
    output = bytearray(struct.pack("<8sI", b"VANPAK01", len(assets)))
    for name, payload in assets:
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
    try:
        report = json.dumps(build(args.root, args.output), indent=2) + "\n"
    except (OSError, ValueError) as exc:
        parser.exit(1, f"Could not build runtime pack: {exc}\n")
    if args.manifest:
        args.manifest.write_text(report, encoding="utf-8")
    print(report, end="")
