#!/usr/bin/env python3
"""Validate paired raw and visibility-aware navigation comparisons."""
import argparse
import json
import statistics
from pathlib import Path
from summarize_fusion import PAIRS, METHODS, TRUTHS, load_table, summarize_condition, meets_primary, compare

CONDITIONS=("original","noise","occlusion")
VARIANTS=("ordinary","visibility","adapted")


def summarize(root, pairs=PAIRS):
    ids=[(p,s,t) for p in pairs for s in "ab" for t in range(4)]
    result={}
    for condition in CONDITIONS:
        tables={v:load_table(root/v/condition/"fusion-cases.csv",(condition,),pairs) for v in VARIANTS}
        result[condition]={}
        for v,rows in tables.items():
            summary=summarize_condition(rows,condition,pairs)
            summary["negative_evidence_criterion_met"]=meets_primary(summary)
            summary["median_observations"]=statistics.median(rows[k+(condition,"image")]["observed"] for k in ids)
            for m in METHODS:
                current=[rows[k+(condition,m)] for k in ids]
                previous=[tables["ordinary"][k+(condition,m)] for k in ids]
                if any(a[f]!=b[f] for a,b in zip(current,previous,strict=True) for f in TRUTHS):
                    raise ValueError("Pose truths differ across variants")
                summary["methods"][m]["vs_ordinary_same_method"]=compare(current,previous)
            result[condition][v]=summary
        # Every variant must see the same exported raster; adapter provenance
        # is checked separately by the replay target before navigation.
    result["robustness_criterion_met"]={v:(all(result[c][v]["methods"]["gated_positive"]["joint_success"]>result[c]["ordinary"]["methods"]["gated_positive"]["joint_success"] for c in ("noise","occlusion")) and result["original"][v]["methods"]["gated_positive"]["joint_success"]>=result["original"]["ordinary"]["methods"]["gated_positive"]["joint_success"]) for v in ("visibility","adapted")}
    return result


def main():
    parser=argparse.ArgumentParser(description=__doc__)
    parser.add_argument("root",type=Path);parser.add_argument("output",type=Path)
    parser.add_argument("--manifest",type=Path)
    args=parser.parse_args()
    pairs=PAIRS if not args.manifest else tuple(row.split("\t")[0] for row in args.manifest.read_text().splitlines() if row.split("\t")[1]=="transfer" and row.startswith("holdout_"))
    if not pairs:raise ValueError("No verified tiles")
    args.output.write_text(json.dumps(summarize(args.root,pairs),indent=2,allow_nan=False)+"\n")


if __name__=="__main__":main()
