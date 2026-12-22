#!/usr/bin/env python3
"""Validate measured planar pose records and strip nonreproducible wall time."""
import argparse
import csv
import json
import math
from collections import defaultdict
from pathlib import Path
from statistics import median

METHODS = ("intensity_ncc", "gradient_magnitude_ncc", "unsigned_gradient", "translation_only")
PAIRS = ("controlled", "controlled_same_sun", "controlled_tile59", "controlled_king")


def close(a, b):
    return math.isclose(a, b, rel_tol=1e-8, abs_tol=1e-8)


def analyze(path, stable_path):
    with path.open(newline="") as source:
        reader = csv.DictReader(source)
        fields = [field for field in reader.fieldnames if field != "search_ms"]
        rows = list(reader)
    expected = {(pair, side, str(i), method) for pair in PAIRS for side in "ab"
                for i in range(8) for method in METHODS}
    seen = set()
    truths = {}
    timing = {}
    groups = defaultdict(list)
    for row in rows:
        key = tuple(row[k] for k in ("pair", "query_side", "trial", "method"))
        assert key in expected and key not in seen, f"Invalid/duplicate case: {key}"
        seen.add(key)
        pair, _, _, method = key
        assert row["split"] == ("transfer" if pair == "controlled_king" else "development")
        x, y, roll, scale, px, py, pr, ps, center, meters, angle, size, score, ms = (
            float(row[k]) for k in ("true_x", "true_y", "true_roll", "true_scale", "pred_x",
                                    "pred_y", "pred_roll", "pred_scale", "center_error_px",
                                    "center_error_m", "roll_error_deg", "relative_scale_error",
                                    "score", "search_ms"))
        assert all(math.isfinite(v) for v in (x,y,roll,scale,px,py,pr,ps,center,meters,angle,size,score,ms))
        assert 58 <= x <= 198 and 58 <= y <= 198 and -27 <= roll <= 27 and .8 <= scale <= 1.2
        assert (x, y, roll, scale) == truths.setdefault(key[2], (x, y, roll, scale))
        assert ms > 0 and ms == timing.setdefault(key[:3], ms)
        assert 28 <= px <= 228 and 28 <= py <= 228 and -37.5 <= pr <= 37.5 and .625 <= ps <= 1.375
        assert -1 <= score <= 1
        assert close(center, math.hypot(px-x, py-y)) and close(meters, center*.9)
        assert close(angle, abs(math.remainder(pr-roll,360))) and close(size, abs(ps-scale)/scale)
        assert row["center_success"] == str(int(center<=4))
        assert row["joint_success"] == str(int(center<=4 and angle<=7.5 and size<=.125))
        if method == "translation_only":
            assert pr == 0 and ps == 1
        for dx in (-23.5,23.5):
            for dy in (-23.5,23.5):
                theta = math.radians(pr)
                u = px+ps*(math.cos(theta)*dx-math.sin(theta)*dy)
                v = py+ps*(math.sin(theta)*dx+math.cos(theta)*dy)
                assert 0<=u<=255 and 0<=v<=255
        groups[pair,method].append(row)
        groups["all",method].append(row)
    assert seen==expected, f"Missing cases: {expected-seen}"
    with stable_path.open("w", newline="") as sink:
        writer = csv.DictWriter(sink, fieldnames=fields, extrasaction="ignore", lineterminator="\n")
        writer.writeheader()
        writer.writerows(rows)
    return {pair:{method: {
        "cases":len(groups[pair,method]),
        "center_success":sum(int(r["center_success"]) for r in groups[pair,method]),
        "joint_success":sum(int(r["joint_success"]) for r in groups[pair,method]),
        **{f"median_{f}":median(float(r[f]) for r in groups[pair,method]) for f in
           ("center_error_px","center_error_m","roll_error_deg","relative_scale_error")}}
        for method in METHODS} for pair in (*PAIRS,"all")}, median(timing.values())


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("input_dir", type=Path)
    parser.add_argument("output_dir", type=Path)
    args = parser.parse_args()
    args.output_dir.mkdir(parents=True, exist_ok=True)
    result = {}
    for kind, name in (("repeat_pass","pose-cases.csv"),("same_pass_posthoc","pose-same-pass.csv")):
        result[kind], latency = analyze(args.input_dir/name, args.output_dir/name)
        print(f"{kind}: median combined four-method search {latency:.2f} ms")
    (args.output_dir/"pose-summary.json").write_text(json.dumps(result, indent=2)+"\n")


if __name__ == "__main__":
    main()
