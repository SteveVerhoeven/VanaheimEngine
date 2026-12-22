"""Verify the documented Session 23 still/clip formats, not operator acceptance."""
import argparse
import csv
import json
from pathlib import Path
import struct
import subprocess


def check_still(path):
    data = Path(path).read_bytes()
    if len(data) != 54 + 640 * 360 * 4 or data[:2] != b"BM":
        raise ValueError("Expected an uncompressed 640 x 360 Vanir BMP")
    if struct.unpack_from("<IiiHHI", data, 14) != (40, 640, -360, 1, 32, 0):
        raise ValueError("Unexpected BMP dimensions, orientation, or format")
    if struct.unpack_from("<I", data, 10)[0] != 54 or struct.unpack_from("<I", data, 2)[0] != len(data):
        raise ValueError("Unexpected BMP offsets or size")
    pixels = memoryview(data)[54:]
    if not any(map(any, (pixels[0::4], pixels[1::4], pixels[2::4]))):
        raise ValueError("Still has no rendered color")
    return {"width": 640, "height": 360}


def check_trace(path, frame_ids):
    with Path(path).open(newline="", encoding="utf-8-sig") as file:
        rows = list(csv.DictReader(file))
    if not 2 <= len(rows) <= 100 or len(rows) != len(frame_ids):
        raise ValueError("AVI/CSV frame count mismatch or outside recorder limits")
    if len(set(frame_ids)) < 2:
        raise ValueError("Clip shows no changing frames")
    previous = -1
    for i, row in enumerate(rows):
        try:
            frame, output, source = (int(row[k]) for k in ("frame", "output_ms", "source_elapsed_ms"))
            repeated = row["repeated"]
        except (KeyError, TypeError, ValueError) as error:
            raise ValueError("Invalid trace columns or values") from error
        if frame != i or output != i * 100 or source < previous or repeated not in ("0", "1"):
            raise ValueError(f"Invalid frame number, time, or repeat flag at row {i}")
        if repeated == "1" and (i == 0 or frame_ids[i] != frame_ids[i - 1]):
            raise ValueError(f"Repeated frame flag inconsistent at row {i}")
        previous = source
    return {"frames": len(rows), "distinct_frames": len(set(frame_ids))}


def run_tool(args):
    proc = subprocess.run(args, check=True, capture_output=True, text=True, timeout=30)
    return proc.stdout


def check_clip(clip, trace):
    clip = str(Path(clip).resolve())
    try:
        streams = json.loads(run_tool(["ffprobe", "-v", "error", "-show_streams", "-of", "json", clip]))["streams"]
        v, = streams
        if (v["codec_type"], v["width"], v["height"], v["r_frame_rate"]) != ("video", 320, 180, "10/1"):
            raise ValueError("Wrong video dimensions or rate")
    except (ValueError, KeyError) as error:
        raise ValueError("Expected one silent 320 x 180 video stream at 10 fps") from error
    digests = run_tool(["ffmpeg", "-v", "error", "-i", clip, "-f", "framemd5", "-"])
    frames = [line.rsplit(",", 1)[-1].strip() for line in digests.splitlines() if line and not line.startswith("#")]
    return check_trace(trace, frames)


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--still", required=True, type=Path)
    parser.add_argument("--clip", required=True, type=Path)
    parser.add_argument("--trace", required=True, type=Path)
    args = parser.parse_args()
    try:
        result = {"still": check_still(args.still), "clip": check_clip(args.clip, args.trace),
                  "manual_acceptance": "not established"}
    except (ValueError, OSError, subprocess.SubprocessError) as error:
        parser.exit(1, f"Capture validation failed: {error}\n")
    print(json.dumps(result, indent=2))


if __name__ == "__main__":
    main()
