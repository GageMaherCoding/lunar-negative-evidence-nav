#!/usr/bin/env python3
"""Verify fixed trial inputs and compare the nominal/shifted catalog treatment."""
import argparse
import csv
import json
from pathlib import Path

KEY = ("pair","query_side","trial","observation_source","method")
FIXED = ("true_x","true_y","true_roll","true_scale","observed","split")
POSE = ("pred_x","pred_y","pred_roll","pred_scale","center_error_px",
        "roll_error_deg","relative_scale_error","joint_success")


def index(path):
    with path.open(newline="") as source:
        rows=list(csv.DictReader(source))
    result={tuple(row[k] for k in KEY):row for row in rows}
    if len(result)!=len(rows):
        raise ValueError("Duplicate trial identity")
    return result


def compare(before, after):
    if before.keys()!=after.keys():
        raise ValueError("Unpaired cases")
    for key,row in before.items():
        new=after[key]
        if any(row[k]!=new[k] for k in FIXED):
            raise ValueError(f"Changed fixed trial inputs: {key}")
        if row["method"]=="image" and any(row[k]!=new[k] for k in POSE):
            raise ValueError(f"Catalog correction changed image-only results: {key}")
    results={}
    for method in sorted({r["method"] for r in before.values()}):
        keys=[k for k,r in before.items() if r["method"]==method and r["observation_source"]=="frame"]
        nominal=[int(before[k]["joint_success"]) for k in keys]
        corrected=[int(after[k]["joint_success"]) for k in keys]
        results[method]={"trials":len(keys),"nominal":sum(nominal),"corrected":sum(corrected),
                         "gained":sum(b>a for a,b in zip(nominal,corrected)),
                         "lost":sum(b<a for a,b in zip(nominal,corrected))}
        for label,values in (("nominal",before),("corrected",after)):
            results[method][label+"_center_success"]=sum(float(values[k]["center_error_px"])<=4 for k in keys)
    return results


def main():
    parser=argparse.ArgumentParser(description=__doc__)
    parser.add_argument("nominal",type=Path)
    parser.add_argument("corrected",type=Path)
    parser.add_argument("output",type=Path)
    args=parser.parse_args()
    result=compare(index(args.nominal),index(args.corrected))
    args.output.write_text(json.dumps(result,indent=2)+"\n")


if __name__=="__main__":
    main()
