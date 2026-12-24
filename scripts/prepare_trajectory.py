#!/usr/bin/env python3
"""Prepare sequence camera degradation; record every raster, including blackouts."""
import argparse
import csv
import hashlib
import json
from pathlib import Path
from degrade_camera_frames import HEADER, PIXELS
from spatial_study import spatial_damage
from replay_visibility_study import verify_replay

SCHEDULE = ("original", "original", "interior", "double_noise", "blackout",
            "double_noise", "interior", "original", "original")


def prepare(source, destination, sequences):
    destination.mkdir(parents=True, exist_ok=True)
    with (source / "sequence.csv").open() as manifest:
        rows = list(csv.DictReader(manifest))
    if len(rows) != sequences * len(SCHEDULE) or len({r["frame"] for r in rows}) != len(rows):
        raise ValueError("Unexpected sequence frame count")
    data = {}
    eligible = []
    groups = {}
    for row in rows:
        name = row["frame"]
        step = int(row["trial"])
        condition = row["condition"]
        if not 0 <= step < len(SCHEDULE) or condition != SCHEDULE[step]:
            raise ValueError("Unexpected sequence condition")
        group = (row["pair"], row["query_side"])
        if row["query_side"] not in ("a", "b") or name != f"{group[0]}_{group[1]}_seq_{step}" or not name.replace("_", "").isalnum():
            raise ValueError("Invalid sequence frame ID")
        groups.setdefault(group, set()).add(step)
        raw = (source / f"{name}.pgm").read_bytes()
        # Validate even the frame replaced by blackout.
        raw = spatial_damage(raw, name, "original")
        damaged = HEADER + bytes(PIXELS.size) if condition == "blackout" else spatial_damage(raw, name, condition)
        (destination / f"{name}.pgm").write_bytes(damaged)
        observable = any(damaged[len(HEADER):])
        if observable != (condition != "blackout"):
            raise ValueError("Unexpected fully blank frame")
        if observable:
            eligible.append(row)
        data[name] = {"condition": condition, "pgm_sha256": hashlib.sha256(damaged).hexdigest(),
                      "detector_run": observable}
    if len(groups) != sequences or any(steps != set(range(len(SCHEDULE))) for steps in groups.values()):
        raise ValueError("Incomplete camera sequence")
    if len(eligible) != sequences * (len(SCHEDULE) - 1):
        raise ValueError("Unexpected detector input count")
    with (destination / "frames.csv").open("w", newline="") as sink:
        writer = csv.DictWriter(sink, fieldnames=("frame", "pair", "query_side", "trial", "condition"), lineterminator="\n")
        writer.writeheader()
        writer.writerows(eligible)
    (destination / "sequence-raster-provenance.json").write_text(json.dumps(data, indent=2) + "\n")


def main():
    p = argparse.ArgumentParser(description=__doc__)
    p.add_argument("source", type=Path)
    p.add_argument("destination", type=Path)
    p.add_argument("sequences", type=int)
    p.add_argument("--replay", type=Path)
    a = p.parse_args()
    prepare(a.source, a.destination, a.sequences)
    if a.replay:
        name = "sequence-raster-provenance.json"
        if (a.destination / name).read_bytes() != (a.replay / name).read_bytes():
            raise ValueError("Sequence raster provenance mismatch")
        verify_replay(a.destination, a.replay, a.sequences * (len(SCHEDULE) - 1))


if __name__ == "__main__":
    main()
