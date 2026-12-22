#!/usr/bin/env python3
"""Validate the preregistered crater-pair pilot and summarize non-timing fields."""
import argparse
import csv
import json
import math
from collections import defaultdict
from pathlib import Path
from statistics import median

PAIRS = ("controlled", "controlled_same_sun", "controlled_tile59", "controlled_king")
METHODS = ("geometry", "constant_positive", "constant_all", "size_positive", "size_all",
           "conditioned_positive", "conditioned_all", "latent_all", "unsigned_gradient")
POSE_FIELDS = ("pred_x", "pred_y", "pred_roll", "pred_scale", "center_error_px",
               "roll_error_deg", "relative_scale_error", "joint_success")


def close(a, b):
    return math.isclose(a, b, abs_tol=1e-8, rel_tol=1e-8)


def summarize(rows):
    resolved = [r for r in rows if r["resolved"] == "1"]
    gaps = sorted((r for r in resolved if r["gap"] != ""), key=lambda r: -float(r["gap"]))
    return {
        "cases": len(rows), "resolved": len(resolved),
        "joint_success": sum(r["joint_success"] == "1" for r in resolved),
        "median_center_px_resolved": median(float(r["center_error_px"]) for r in resolved) if resolved else None,
        "median_roll_deg_resolved": median(float(r["roll_error_deg"]) for r in resolved) if resolved else None,
        "median_relative_scale_error_resolved": median(float(r["relative_scale_error"]) for r in resolved) if resolved else None,
        "defined_gaps": len(gaps),
        "wrong_at_50_percent_all_cases": (
            sum(r["joint_success"] != "1" for r in gaps[:len(rows)//2])
            if len(gaps) >= len(rows)//2 else None)
    }


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("input", type=Path)
    parser.add_argument("outdir", type=Path)
    args = parser.parse_args()
    args.outdir.mkdir(parents=True, exist_ok=True)
    with args.input.open(newline="") as stream:
        reader = csv.DictReader(stream)
        fields = [f for f in reader.fieldnames if f != "search_ms"]
        rows = list(reader)
    expected = {(p,s,str(t),m) for p in PAIRS for s in "ab" for t in range(8) for m in METHODS}
    seen = set()
    truths = {}
    metadata = {}
    timings = {}
    groups = defaultdict(list)
    for row in rows:
        assert len(row) == 26 and None not in row
        key = tuple(row[k] for k in ("pair","query_side","trial","method"))
        assert key in expected and key not in seen
        seen.add(key)
        pair, _, trial, method = key
        assert row["split"] == ("transfer" if pair=="controlled_king" else "development")
        x,y,roll,scale = (float(row[k]) for k in ("true_x","true_y","true_roll","true_scale"))
        assert 80<=x<=176 and 80<=y<=176 and -27<=roll<=27 and .8<=scale<=1.2
        assert truths.setdefault(trial,(x,y,roll,scale))==(x,y,roll,scale)
        obs,n,oracle,resolved = (int(row[k]) for k in ("observed","candidates","oracle_joint","resolved"))
        assert obs>=0 and n>=0 and oracle in (0,1) and resolved in (0,1) and oracle<=n
        assert metadata.setdefault(key[:3],(obs,n,oracle))==(obs,n,oracle)
        pixel=method=="unsigned_gradient"
        assert resolved==(1 if pixel else int(n>0))
        latency=float(row["search_ms"])
        assert math.isfinite(latency) and latency>=0
        assert timings.setdefault((*key[:3],pixel),latency)==latency
        if resolved:
            px,py,pr,ps,center,angle,size=(float(row[k]) for k in POSE_FIELDS[:-1])
            assert 28<=px<=228 and 28<=py<=228 and -37.5<=pr<=37.5 and .625<=ps<=1.375
            extent=47.5*ps*(abs(math.cos(math.radians(pr)))+abs(math.sin(math.radians(pr))))
            assert px-extent>=-1e-8 and py-extent>=-1e-8 and px+extent<=255+1e-8 and py+extent<=255+1e-8
            assert close(center,math.hypot(px-x,py-y)) and close(angle,abs(math.remainder(pr-roll,360)))
            assert close(size,abs(ps-scale)/scale)
            assert row["joint_success"]==str(int(center<=4 and angle<=7.5 and size<=.125))
            assert math.isfinite(float(row["score"]))
            if pixel:
                assert not row["expected"] and not row["matched"] and not row["gap"]
            else:
                matched,expected_count=int(row["matched"]),int(row["expected"])
                assert 2<=matched<=min(obs,expected_count)
                assert int(row["joint_success"])<=oracle
                assert bool(row["gap"])==(n>1)
                if row["gap"]:
                    assert math.isfinite(float(row["gap"])) and float(row["gap"])>=0
        else:
            assert all(row[k]=="" for k in (*POSE_FIELDS,"expected","matched","score","gap"))
        groups[pair,method].append(row)
        groups["all",method].append(row)
    assert seen==expected
    summary={}
    for pair in (*PAIRS,"all"):
        geom=groups[pair,"geometry"]
        summary[pair]={
            "oracle_joint":sum(int(r["oracle_joint"]) for r in geom),
            "median_observed":median(int(r["observed"]) for r in geom),
            "median_scored_candidates":median(int(r["candidates"]) for r in geom),
            "methods":{m:summarize(groups[pair,m]) for m in METHODS}
        }
    # Explicitly posthoc: fallback on no crater candidate. This is not a
    # prospective result and is not used to change the preregistered metrics.
    for pair in (*PAIRS,"all"):
        geom=groups[pair,"geometry"]
        pix=groups[pair,"unsigned_gradient"]
        assert all((a["pair"],a["query_side"],a["trial"])==(b["pair"],b["query_side"],b["trial"]) for a,b in zip(geom,pix))
        summary[pair]["posthoc_geometry_with_pixel_fallback"] = summarize(
            [a if a["resolved"]=="1" else b for a,b in zip(geom,pix)])
    with (args.outdir/"crater-pose-cases.csv").open("w",newline="") as sink:
        writer=csv.DictWriter(sink,fieldnames=fields,extrasaction="ignore",lineterminator="\n")
        writer.writeheader();writer.writerows(rows)
    (args.outdir/"crater-pose-summary.json").write_text(json.dumps(summary,indent=2)+"\n")
    print("Median crater-pair search ms:",median(v for k,v in timings.items() if not k[-1]))
    print("Median shared image-search ms:",median(v for k,v in timings.items() if k[-1]))


if __name__=="__main__":
    main()
