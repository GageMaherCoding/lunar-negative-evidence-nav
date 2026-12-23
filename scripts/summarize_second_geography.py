#!/usr/bin/env python3
"""Paired navigation results on the coverage-verified second-site manifest."""
import argparse
import json
import statistics
from pathlib import Path
from summarize_fusion import CONDITIONS, METHODS, load, summarize


def report(data, cases):
    tiles={}
    for row in (data/"manifest.tsv").read_text().splitlines():
        name,split,_,_,_,spacing=row.split("\t")
        if split=="transfer" and name.startswith("holdout_"):
            tiles[name]=float(spacing)
    if not tiles:raise ValueError("No verified transfer tiles")
    result=summarize(load(cases,tuple(tiles)),tuple(tiles))
    result["tiles_m_per_pixel"]=tiles
    rows=load(cases,tuple(tiles))
    for condition in CONDITIONS:
        summary=result[condition]
        summary["frozen_fusion_improves_image"]=(summary["methods"]["gated_positive"]["joint_success"]>summary["methods"]["image"]["joint_success"])
        for method in METHODS:
            summary["methods"][method]["median_center_error_m_by_tile"]={
                p:statistics.median(rows[p,s,t,condition,method]["center_error_px"]*tiles[p] for s in "ab" for t in range(4)) for p in tiles}
    return result


def main():
    parser=argparse.ArgumentParser(description=__doc__)
    parser.add_argument("data",type=Path);parser.add_argument("cases",type=Path);parser.add_argument("output",type=Path)
    args=parser.parse_args();args.output.write_text(json.dumps(report(args.data,args.cases),indent=2,allow_nan=False)+"\n")


if __name__=="__main__":main()
