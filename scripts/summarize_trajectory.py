#!/usr/bin/env python3
"""Validate and summarize the frozen sequence experiment without counting abstentions as errors."""
import argparse
import csv
import json
import math
from collections import defaultdict
from pathlib import Path
from prepare_trajectory import SCHEDULE

METHODS = ("vision_raw", "vision_base", "vision_absence", "track_base", "track_absence")
TILES = {
    "highland_reiner": ("holdout_highland_199", "holdout_highland_214", "holdout_reiner_401"),
    "march_impact": ("holdout_march_368", "holdout_march_370"),
}
POSE = ("x", "y", "roll", "scale")


def counts(rows):
    result = {"frames": len(rows), "correct": 0, "wrong": 0, "unavailable": 0,
              "motion_only": 0, "motion_only_correct": 0}
    for r in rows:
        if r["source"] == "unavailable":
            result["unavailable"] += 1
        else:
            correct = r["joint_success"] == "1"
            result["correct" if correct else "wrong"] += 1
            if r["source"] == "motion_only":
                result["motion_only"] += 1
                result["motion_only_correct"] += correct
    return result


def vector(row, prefix):
    return tuple(float(row[prefix + k]) for k in POSE)


def close(a, b):
    return all(math.isclose(x, y, rel_tol=1e-11, abs_tol=1e-11) for x, y in zip(a, b, strict=True))


def validate_frame(rows, previous, step):
    raw = rows["vision_raw"]
    truth = vector(raw, "true_")
    motion = tuple(float(raw[k]) for k in ("measured_dx", "measured_dy", "measured_droll", "measured_dscale"))
    if not all(map(math.isfinite, truth + motion)) or truth[3] <= 0:
        raise ValueError("Invalid true pose or motion")
    if raw["condition"] != SCHEDULE[step] or int(raw["visible_pixels"]) not in range(9217):
        raise ValueError("Unexpected condition or visibility")
    blank = int(raw["visible_pixels"]) == 0
    if blank != (SCHEDULE[step] == "blackout"):
        raise ValueError("Unexpected blackout")
    shared = ("frame", "condition", "true_x", "true_y", "true_roll", "true_scale",
              "measured_dx", "measured_dy", "measured_droll", "measured_dscale",
              "visible_pixels", "observed", "base_probability", "absence_probability")
    for method, r in rows.items():
        if any(r[k] != raw[k] for k in shared):
            raise ValueError("Frame inputs differ between methods")
        if r["source"] not in ("vision", "motion_only", "unavailable"):
            raise ValueError("Unknown source")
        if r["source"] == "unavailable":
            if any(r[k] for k in ("pred_x", "pred_y", "pred_roll", "pred_scale", "center_error_px",
                                  "roll_error_deg", "relative_scale_error", "joint_success", "output_confidence")):
                raise ValueError("Unavailable row contains an estimate")
        else:
            pred = vector(r, "pred_")
            if not all(map(math.isfinite, pred)) or pred[3] <= 0:
                raise ValueError("Invalid predicted pose")
            center = math.hypot(pred[0]-truth[0], pred[1]-truth[1])
            roll = abs(math.remainder(pred[2]-truth[2], 360))
            scale = abs(pred[3]-truth[3])/truth[3]
            if not close((center, roll, scale), tuple(float(r[k]) for k in
                         ("center_error_px", "roll_error_deg", "relative_scale_error"))):
                raise ValueError("Incorrect pose errors")
            if r["joint_success"] != str(int(center <= 4 and roll <= 7.5 and scale <= .125)):
                raise ValueError("Incorrect success label")
        if r["source"] != "vision" and r["output_confidence"]:
            raise ValueError("Nonvisual estimate carries visual confidence")
        age = int(r["motion_frames"])
        if r["source"] == "motion_only":
            prior = previous.get(method)
            if not method.startswith("track_") or not prior or prior["source"] == "unavailable" or age != int(prior["motion_frames"])+1 or not 1 <= age <= 2:
                raise ValueError("Invalid propagation age")
            if not close(vector(r, "pred_"), tuple(x+y for x,y in zip(vector(prior, "pred_"), motion, strict=True))):
                raise ValueError("Motion propagation differs from measurement")
        elif age != 0:
            raise ValueError("Non-motion row carries propagation age")
    if blank:
        if raw["source"] != "unavailable" or raw["base_probability"] or raw["absence_probability"] or int(raw["observed"]) != 0:
            raise ValueError("Blackout produced visual evidence")
    elif raw["source"] != "vision":
        raise ValueError("Observable frame did not produce raw estimate")
    for suffix in ("base", "absence"):
        visual, tracked = rows["vision_"+suffix], rows["track_"+suffix]
        p = None if blank else float(raw[suffix+"_probability"])
        if p is not None and not 0 <= p <= 1:
            raise ValueError("Invalid confidence probability")
        accepted = p is not None and p >= .8
        if accepted:
            if any(r["source"] != "vision" or r["output_confidence"] != raw[suffix+"_probability"] or
                   not close(vector(r, "pred_"), vector(raw, "pred_")) for r in (visual, tracked)):
                raise ValueError("Accepted camera estimate differs")
        elif visual["source"] != "unavailable" or tracked["source"] == "vision":
            raise ValueError("Rejected estimate emitted as vision")


def summarize(root):
    all_rows = []
    sequences = {}
    for study, tiles in TILES.items():
        path = root / study / "trajectory-cases.csv"
        grouped = defaultdict(dict)
        with path.open() as source:
            for r in csv.DictReader(source):
                if None in r or any(v is None for v in r.values()):
                    raise ValueError("Malformed case row")
                key = (r["pair"], r["query_side"], int(r["step"]))
                if r["method"] not in METHODS or r["method"] in grouped[key]:
                    raise ValueError("Unexpected or duplicate method")
                grouped[key][r["method"]] = r
        expected = {(tile, side, step) for tile in tiles for side in ("a", "b") for step in range(len(SCHEDULE))}
        if set(grouped) != expected:
            raise ValueError("Unexpected sequence set")
        for tile in tiles:
            for side in ("a", "b"):
                previous = {}
                sequence = []
                for step in range(len(SCHEDULE)):
                    rows = grouped[tile, side, step]
                    if set(rows) != set(METHODS):
                        raise ValueError("Missing comparator")
                    validate_frame(rows, previous, step)
                    previous = rows
                    sequence.extend(rows.values())
                sequences[tile+"_"+side] = {m: counts([r for r in sequence if r["method"] == m]) for m in METHODS}
                all_rows.extend(sequence)
    def describe(rows):
        return {m: counts([r for r in rows if r["method"] == m]) for m in METHODS}
    overall = describe(all_rows)
    raw, base, tracked, absence = (overall[m] for m in ("vision_raw", "vision_base", "track_base", "track_absence"))
    return {"sequences": len(sequences), "frames": len(all_rows)//len(METHODS), "overall": overall,
            "by_condition": {c: describe([r for r in all_rows if r["condition"] == c]) for c in dict.fromkeys(SCHEDULE)},
            "by_geography": {s: describe([r for r in all_rows if r["pair"] in tiles]) for s, tiles in TILES.items()},
            "by_sequence": sequences, "final_frame": describe([r for r in all_rows if int(r["step"]) == len(SCHEDULE)-1]),
            "primary_criterion_met": tracked["correct"] > raw["correct"] and tracked["wrong"] <= raw["wrong"] and tracked["unavailable"] < base["unavailable"],
            "absence_criterion_met": absence["correct"] > tracked["correct"] and absence["wrong"] <= tracked["wrong"]}


if __name__ == "__main__":
    p = argparse.ArgumentParser(description=__doc__)
    p.add_argument("root", type=Path)
    p.add_argument("output", type=Path)
    a = p.parse_args()
    a.output.write_text(json.dumps(summarize(a.root), indent=2)+"\n")
