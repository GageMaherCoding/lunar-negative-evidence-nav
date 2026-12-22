#!/usr/bin/env python3
"""Reject incomplete, inconsistent or truth-leaking result bookkeeping."""
import argparse
import csv
import hashlib
import json
import math
from collections import defaultdict
from pathlib import Path

from summarize_rankings import RANKERS, read_csv

FUSED = "rank_fusion"
METHODS = {"intensity_ncc", "absolute_ncc", "gradient_magnitude_ncc",
           "unsigned_gradient", FUSED}


def require(condition, message):
    if not condition:
        raise ValueError(message)


def case(row):
    return row["pair"], row["query_side"], int(row["query_x"]), int(row["query_y"])


def validate(data, results):
    provenance = json.loads((data/"provenance.json").read_text())
    for pair in provenance["pairs"]:
        for name, sha in pair["output_sha256"].items():
            path = data/pair["pair"]/name
            require(hashlib.sha256(path.read_bytes()).hexdigest()==sha, f"Changed input: {path}")
    retrieval, shortlist, rankings = (read_csv(results/name) for name in
                                        ("retrieval.csv", "shortlist.csv", "rankings.csv"))
    groups, candidates, ranked = defaultdict(dict), defaultdict(dict), defaultdict(dict)
    for row in retrieval:
        key = case(row)
        require(row["method"] not in groups[key], f"Duplicate retrieval method {key}")
        groups[key][row["method"]] = row
    for row in shortlist:
        key = case(row)
        pos = int(row["map_x"]), int(row["map_y"])
        require(pos not in candidates[key], f"Duplicate candidate {key}: {pos}")
        require(all(0<=v<=192 and v%4==0 for v in pos), "Invalid candidate origin")
        require(int(row["fused_rank"])>0, "Invalid full-map rank")
        err = math.hypot(pos[0]-key[2],pos[1]-key[3])
        require(math.isclose(err,float(row["error_px"]),rel_tol=1e-9,abs_tol=1e-9), "Candidate error mismatch")
        candidates[key][pos] = row
    for row in rankings:
        key = case(row)
        pos = int(row["map_x"]), int(row["map_y"])
        require(row["method"] not in ranked[key], f"Duplicate ranker {key}")
        require(pos in candidates[key], f"Ranker escaped shortlist {key}")
        require(math.isclose(float(row["error_px"]),float(candidates[key][pos]["error_px"]),
                             abs_tol=1e-9,rel_tol=1e-9), "Ranker error mismatch")
        require(int(row["visual_rank"])==int(candidates[key][pos]["fused_rank"]), "Ranker visual rank differs")
        require(math.isfinite(float(row["gap"])) and float(row["gap"])>=0, "Invalid ranking confidence")
        require(int(row["matched"])<=min(int(row["expected"]),int(row["observed"])), "Invalid association cardinality")
        ranked[key][row["method"]] = row
    expected = {(p["pair"],side,x,y) for p in provenance["pairs"] for side in "ab"
                for x in (24,72,120,168) for y in (24,72,120,168)}
    require(set(groups)==set(candidates)==set(ranked)==expected, "Incomplete evaluation cases")
    for key in expected:
        require(set(groups[key])==METHODS and set(ranked[key])==set(RANKERS), "Missing method")
        fused = groups[key][FUSED]
        pixel = ranked[key]["pixel_rank"]
        require((fused["map_x"],fused["map_y"])==(pixel["map_x"],pixel["map_y"]), "Pixel-only ranking differs from frozen retrieval")
        best = min(float(c["error_px"]) for c in candidates[key].values())
        require(math.isclose(best,float(fused["shortlist_error_px"]),rel_tol=1e-9,abs_tol=1e-9), "Shortlist recall mismatch")
        require(len(candidates[key])==int(fused["shortlist_size"]), "Shortlist count mismatch")

    replay = read_csv(results/"latent_replay.csv")
    require(len(replay)==len(expected) and {case(r) for r in replay}==expected, "Incomplete latent reliability replay")
    for row in replay:
        key=case(row)
        pos=int(row["map_x"]),int(row["map_y"])
        require(pos in candidates[key], "Latent candidate escaped shortlist")
        require(math.isclose(float(row["error_px"]),float(candidates[key][pos]["error_px"]),rel_tol=1e-9,abs_tol=1e-9), "Latent replay error mismatch")
        require(int(row["visual_rank"])==int(candidates[key][pos]["fused_rank"]), "Incorrect latent visual rank")
        require(0.20-1e-12<=float(row["posterior_mean_reliability"])<=1+1e-12, "Invalid reliability posterior")
        require(math.isfinite(float(row["gap"])) and float(row["gap"])>=0, "Invalid latent score gap")
        require(int(row["matched"])<=min(int(row["expected"]),int(row["observed"])), "Invalid latent association cardinality")

    models = read_csv(results/"models.csv")
    calib = read_csv(results/"calibration.csv")
    labels = set()
    for row in calib:
        key = row["pass_id"],row["label_id"]
        require(key not in labels, f"Repeated calibration observation {key}")
        labels.add(key)
        for name in ("constant","size","conditioned"):
            require(0<float(row[name])<1, "Invalid fitted probability")
    train = [r for r in calib if r["split"]=="development"]
    require(all(int(m["training_samples"])==len(train) for m in models), "Training count differs from development-only samples")
    require(all(float(m["clutter_per_pixel"])>0 for m in models), "Invalid clutter")
    print(f"Verified {len(expected)} windows, {len(shortlist)} unique shortlist positions, {len(calib)} calibration observations.")


if __name__ == "__main__":
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("data", type=Path)
    parser.add_argument("results", type=Path)
    args = parser.parse_args()
    validate(args.data,args.results)
