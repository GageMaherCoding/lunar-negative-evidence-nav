#!/usr/bin/env python3
"""Generate deterministic noise and obscuration on exported 96px camera rasters."""
import argparse
import hashlib
import json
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


def generate(source, destination, expected_count=24):
    names = frames(source, expected_count)
    for condition in CONDITIONS:
        target = destination / condition
        target.mkdir(parents=True, exist_ok=True)
        shutil.copyfile(source / "frames.csv", target / "frames.csv")
        for name in names:
            (target / f"{name}.pgm").write_bytes(degrade((source / f"{name}.pgm").read_bytes(), name, condition))


def verify(directory, provenance_root, expected_count=24):
    for condition in CONDITIONS:
        target = directory / condition
        provenance = json.loads((provenance_root / condition / "frame-detector-provenance.json").read_text())
        names = frames(target, expected_count)
        if set(names) != set(provenance["frames"]):
            raise ValueError(f"Unexpected provenance frame set: {condition}")
        for name in names:
            digest = hashlib.sha256((target / f"{name}.pgm").read_bytes()).hexdigest()
            if digest != provenance["frames"][name]["pgm_sha256"]:
                raise ValueError(f"Altered image hash mismatch: {condition}/{name}")


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("source", type=Path)
    parser.add_argument("destination", type=Path)
    parser.add_argument("--verify-provenance", type=Path)
    parser.add_argument("--expected-count", type=int, default=24)
    args = parser.parse_args()
    generate(args.source, args.destination, args.expected_count)
    if args.verify_provenance:
        verify(args.destination, args.verify_provenance, args.expected_count)


if __name__ == "__main__":
    main()
