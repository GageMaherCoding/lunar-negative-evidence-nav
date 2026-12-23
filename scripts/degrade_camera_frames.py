#!/usr/bin/env python3
"""Generate deterministic noise and obscuration on exported 96px camera rasters."""
import argparse
import hashlib
import random
import shutil
import struct
from pathlib import Path

from infer_frame_detections import frames

SIZE = 96
HEADER = b"P5\n96 96\n65535\n"
PIXELS = struct.Struct(f">{SIZE * SIZE}H")
CONDITIONS = ("noise", "occlusion")


def degrade(raw, name, condition):
    if len(raw) != len(HEADER) + PIXELS.size or not raw.startswith(HEADER):
        raise ValueError("Invalid 96x96 camera raster")
    pixels = list(PIXELS.unpack_from(raw, len(HEADER)))
    if condition == "noise":
        ordered = sorted(pixels)
        lo, hi = (ordered[(len(pixels)-1)*q//10] for q in (1, 9))
        amplitude = (hi-lo)//2
        rng = random.Random(int.from_bytes(hashlib.sha256(name.encode("utf-8")).digest()[:8], "big"))
        pixels = [max(0, min(65535, value + rng.randint(-amplitude, amplitude))) for value in pixels]
    elif condition == "occlusion":
        for y in range(SIZE):
            pixels[y*SIZE+32:y*SIZE+64] = [0]*32
    else:
        raise ValueError(f"Unknown condition {condition}")
    return HEADER + PIXELS.pack(*pixels)


def generate(source, destination):
    names = frames(source, 24)
    for condition in CONDITIONS:
        target = destination / condition
        target.mkdir(parents=True, exist_ok=True)
        shutil.copyfile(source / "frames.csv", target / "frames.csv")
        for name in names:
            (target / f"{name}.pgm").write_bytes(degrade((source / f"{name}.pgm").read_bytes(), name, condition))


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("source", type=Path)
    parser.add_argument("destination", type=Path)
    args = parser.parse_args()
    generate(args.source, args.destination)


if __name__ == "__main__":
    main()
