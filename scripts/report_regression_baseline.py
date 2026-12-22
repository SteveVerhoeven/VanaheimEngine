#!/usr/bin/env python3
"""Summarize Vanir frame-profiler data without equating WARP with hardware."""
import argparse
import csv
import json
import math
import re
import statistics
from pathlib import Path


def timings(values, missing=0):
    ordered = sorted(values)
    return {
        "unit": "ms", "samples": len(ordered), "missing": missing,
        "mean": statistics.fmean(ordered) if ordered else None,
        "p95_nearest_rank": ordered[math.ceil(0.95 * len(ordered)) - 1] if ordered else None,
        "max": ordered[-1] if ordered else None,
    }


def duration(text):
    value = float(text)
    if not math.isfinite(value) or value < 0:
        raise ValueError("timings must be finite and nonnegative")
    return value


def read_frames(path):
    cpu, gpu, modes = [], [], set()
    previous = -1
    with path.open(encoding="utf-8-sig", newline="") as stream:
        rows = csv.DictReader(stream)
        if not rows.fieldnames or len(rows.fieldnames) != len(set(rows.fieldnames)):
            raise ValueError("missing or duplicate CSV headers")
        if not {"frame", "mode", "cpu_ms", "gpu_ms"}.issubset(rows.fieldnames):
            raise ValueError("CSV requires frame, mode, cpu_ms and gpu_ms")
        for row in rows:
            if None in row or None in row.values():
                raise ValueError("invalid CSV row width")
            frame = int(row["frame"])
            if frame <= previous:
                raise ValueError("frame IDs must be nonnegative and strictly increasing")
            previous = frame
            mode = row["mode"]
            if mode not in {"editor", "play"}:
                raise ValueError("mode must be editor or play")
            modes.add(mode)
            cpu.append(duration(row["cpu_ms"]))
            if row["gpu_ms"].strip():
                gpu.append(duration(row["gpu_ms"]))
    if not cpu or len(modes) != 1:
        raise ValueError("expected at least one frame from exactly one mode")
    return cpu, gpu, modes.pop()


def counter(value, source, parser):
    if (value is None) != (source is None):
        parser.error("memory measurements require both a byte value and a counter label")
    if value is not None and (value < 0 or not source.strip()):
        parser.error("memory requires nonnegative bytes and a nonempty counter label")
    return {"unit": "bytes", "value": value, "counter": source,
            "status": "reported" if value is not None else "not measured"}


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("csv", type=Path)
    parser.add_argument("--commit", required=True, help="exact source/build commit, 40 hexadecimal digits")
    parser.add_argument("--arch", choices=("x64", "x86"), required=True)
    parser.add_argument("--provenance", choices=("fixture", "warp", "physical"), required=True)
    parser.add_argument("--scene", required=True, help="public-safe scene label, never a local path")
    parser.add_argument("--viewport", required=True, help="viewport width x height, e.g. 1920x1080")
    parser.add_argument("--adapter", help="public-safe GPU model and driver label, mandatory for physical")
    parser.add_argument("--private-bytes", type=int)
    parser.add_argument("--private-counter")
    parser.add_argument("--gpu-bytes", type=int)
    parser.add_argument("--gpu-counter")
    args = parser.parse_args()
    if not re.fullmatch(r"[a-fA-F0-9]{40}", args.commit):
        parser.error("--commit requires the full Git SHA")
    if not re.fullmatch(r"[1-9][0-9]*x[1-9][0-9]*", args.viewport):
        parser.error("--viewport requires positive width and height")
    if not args.scene.strip():
        parser.error("--scene requires a label")
    if args.provenance == "physical" and not (args.adapter or "").strip():
        parser.error("physical provenance requires an adapter and driver label")
    private = counter(args.private_bytes, args.private_counter, parser)
    gpu_memory = counter(args.gpu_bytes, args.gpu_counter, parser)
    try:
        cpu, gpu, mode = read_frames(args.csv)
    except OSError:
        parser.exit(2, "error: unable to open profiler CSV\n")
    except (ValueError, KeyError, csv.Error, UnicodeError):
        parser.exit(2, "error: malformed or mixed-mode profiler CSV; check the header, row widths, IDs and durations\n")
    print(json.dumps({
        "schema_version": 1, "commit": args.commit.lower(), "arch": args.arch,
        "provenance": args.provenance, "scene": args.scene, "viewport": args.viewport,
        "adapter": args.adapter, "mode": mode, "frame_samples": len(cpu),
        "cpu": timings(cpu), "gpu_render": timings(gpu, len(cpu) - len(gpu)),
        "memory": {"process_private": private, "gpu": gpu_memory},
        "limitations": [
            "Metadata and optional counter values are operator-reported, not independently attested.",
            "Fixture data is synthetic; WARP data is software-rendered; neither is physical GPU evidence.",
            "A build architecture label is not evidence that an executable was run on that architecture.",
        ],
    }, indent=2, allow_nan=False))


if __name__ == "__main__":
    main()
