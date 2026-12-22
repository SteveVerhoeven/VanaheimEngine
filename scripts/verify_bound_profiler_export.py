#!/usr/bin/env python3
"""Check exact, previously identified bound profiler results; not package attestation."""
import argparse
import csv
import hashlib
import io
import json
from pathlib import Path
import re


def check(condition, message):
    if not condition:
        raise ValueError(message)


def verify(directory, source, arch, pid, launch=None, expect_warp=False):
    check(re.fullmatch(r"[a-f0-9]{40}", source), "expected checkout identity required")
    check(arch in ("x64", "x86") and type(pid) is int and pid > 0, "expected architecture/PID required")
    directory = Path(directory)
    check(not directory.is_symlink() and directory.is_dir(), "expected direct export directory")
    for name in ("manifest.json", "frames.csv"):
        path = directory / name
        check(not path.is_symlink() and path.is_file(), "missing or indirect payload")
        check(0 < path.stat().st_size <= 2 * 1024 * 1024, "invalid payload size")
    manifest = json.loads((directory / "manifest.json").read_text(encoding="utf-8"))
    check(type(manifest) is dict and type(manifest.get("schema")) is int and manifest["schema"] == 1, "invalid schema")
    export_id = manifest.get("export_id")
    launch_id = manifest.get("launch_id")
    for key in (export_id, launch_id):
        check(isinstance(key, str) and re.fullmatch(r"[a-f0-9]{32}", key), "invalid run identity")
    check(directory.name == "profiler-export-" + export_id, "export directory identity mismatch")
    check(type(manifest.get("pid")) is int and manifest["pid"] == pid, "process mismatch")
    check(launch is None or launch_id == launch, "launch identity mismatch")
    check(manifest.get("source_provenance") == "compiled-checkout" and
          manifest.get("source") == source and manifest.get("architecture") == arch, "checkout/architecture mismatch")

    payload = (directory / "frames.csv").read_bytes()
    check(hashlib.sha256(payload).hexdigest() == manifest.get("csv_sha256"), "CSV digest mismatch")
    reader = csv.DictReader(io.StringIO(payload.decode("ascii"), newline=""))
    check(reader.fieldnames is not None and reader.fieldnames[:2] == ["frame", "mode"], "CSV schema mismatch")
    rows = list(reader)
    count = manifest.get("samples")
    check(type(count) is int and len(rows) == count and 0 < count <= 240, "sample count mismatch")
    first = manifest.get("first_frame")
    last = manifest.get("last_frame")
    check(type(first) is int and type(last) is int and first >= 0 and last >= first, "invalid frame interval")
    check([row.get("frame") for row in rows] == [str(first + i) for i in range(count)] and
          last == first + count - 1, "frame interval mismatch")
    modes = {row.get("mode") for row in rows}
    check(modes <= {"editor", "play"} and manifest.get("mode") ==
          (next(iter(modes)) if len(modes) == 1 else "mixed"), "mode mismatch")

    driver = manifest.get("requested_driver")
    fallback = manifest.get("fallback_attempted")
    created = manifest.get("device_created")
    observed = manifest.get("observed_adapter")
    check(driver in ("warp", "hardware") and type(fallback) is bool and type(created) is bool and
          observed in ("unknown", "software", "non-software") and not (driver == "warp" and fallback),
          "invalid adapter observation")
    expected = "unknown"
    if created and observed == "software":
        expected = "software"
    elif created and observed == "non-software" and driver == "hardware" and not fallback:
        expected = "hardware"
    check(manifest.get("classification") == expected, "adapter classification contradiction")
    if expect_warp:
        check(driver == "warp" and not fallback and expected == "software", "not an observed forced-WARP run")
    return export_id, launch_id, expected


if __name__ == "__main__":
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--source", required=True, help="independently verified exact checkout SHA")
    parser.add_argument("--arch", required=True, choices=["x64", "x86"])
    parser.add_argument("--pid", required=True, type=int, help="observed launched process ID")
    parser.add_argument("--expect-warp", action="store_true")
    parser.add_argument("exports", type=Path, nargs="+")
    args = parser.parse_args()
    launch = None
    ids = set()
    try:
        for directory in args.exports:
            export, launch, classification = verify(directory, args.source, args.arch, args.pid, launch, args.expect_warp)
            check(export not in ids, "reused export identity")
            ids.add(export)
            print(f"Bound export verified: {classification}; package attestation not attempted")
    except (OSError, ValueError, UnicodeError) as exc:
        parser.exit(1, f"Bound export rejected: {exc}\n")
