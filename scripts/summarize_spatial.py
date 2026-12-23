#!/usr/bin/env python3
"""Check detector provenance, spatial mask counts and paired navigation outcomes."""
import argparse
import csv
import json
import statistics
from pathlib import Path
from spatial_study import CONDITIONS, VARIANTS
from summarize_fusion import PAIRS, METHODS, TRUTHS, load_table, summarize_condition, compare, meets_primary

STUDIES = {"highland_reiner": PAIRS,
           "march_impact": ("holdout_march_368","holdout_march_370")}


def mask_counts(path, names):
    values={}
    with path.open(newline="") as source:
        for row in csv.DictReader(source):
            name=row["frame"]
            count=int(row["visible_pixels"])
            if name in values or name not in names or not 0<count<=96*96:
                raise ValueError("Invalid mask-count row")
            values[name]=count
    if set(values)!=names:
        raise ValueError("Missing mask-count rows")
    return values


def check_masks(counts, column, adapted):
    names=set(counts["column"])
    if any(set(records)!=names for records in (*counts.values(),column,adapted)):
        raise ValueError("Missing mask or provenance rows")
    for frame in names:
        base=counts["column"][frame]
        spatial=counts["spatial"][frame]
        if not (0<spatial<=base<=9216):
            raise ValueError("Spatial mask must extend column mask")
        if base!=96*column[frame]["visible_columns"] or spatial!=adapted[frame]["visible_pixels"] or spatial!=counts["adapted"][frame]:
            raise ValueError("C++ and detector mask counts differ")
        if column[frame]["pgm_sha256"]!=adapted[frame]["pgm_sha256"]:
            raise ValueError("Adapters saw different camera rasters")
        if spatial==base and column[frame]["chip_sha256"]!=adapted[frame]["chip_sha256"]:
            raise ValueError("Identical mask produced a different detector input")


def summarize(root,pairs):
    ids=[(p,s,t) for p in pairs for s in "ab" for t in range(4)]
    names={f"{p}_{s}_{t}" for p,s,t in ids}
    result={}
    truth={}
    for condition in CONDITIONS:
        record={v:json.loads((root/v/condition/"frame-detector-provenance.json").read_text())
                for v in ("column","adapted")}
        if record["column"]["adapter"]!="visible_resize" or record["adapted"]["adapter"]!="spatial_resize":
            raise ValueError("Unexpected detector adapter")
        for field in ("checkpoint_sha256","backbone_config_sha256","torch_version","numpy_version","confidence_threshold","target_dn"):
            if record["column"][field]!=record["adapted"][field]:
                raise ValueError("Detector setup changed")
        masks={v:mask_counts(root/v/condition/"visibility-counts.csv",names) for v in VARIANTS}
        check_masks(masks,record["column"]["frames"],record["adapted"]["frames"])
        tables={v:load_table(root/v/condition/"fusion-cases.csv",(condition,),pairs) for v in VARIANTS}
        result[condition]={}
        for v,table in tables.items():
            info=summarize_condition(table,condition,pairs)
            info["negative_evidence_criterion_met"]=meets_primary(info)
            info["median_observations"]=statistics.median(table[k+(condition,"image")]["observed"] for k in ids)
            info["median_visible_pixels"]=statistics.median(masks[v].values())
            for k in ids:
                r=table[k+(condition,"gated_positive")]
                t=tuple(r[f] for f in TRUTHS)
                if k in truth and truth[k]!=t:
                    raise ValueError("Pose truth changed across variants or conditions")
                truth[k]=t
            for method in METHODS:
                rows=[table[k+(condition,method)] for k in ids]
                base=[tables["column"][k+(condition,method)] for k in ids]
                info["methods"][method]["vs_column_same_method"]=compare(rows,base)
            result[condition][v]=info
    return result


def pooled(studies):
    result={}
    for c in CONDITIONS:
        result[c]={}
        for v in VARIANTS:
            result[c][v]={}
            for m in METHODS:
                groups=[s[c][v]["methods"][m] for s in studies.values()]
                result[c][v][m]={f:sum(r[f] for r in groups) for f in ("joint_success","trials")}
                result[c][v][m]["vs_column_same_method"]={key:sum(r["vs_column_same_method"][key] for r in groups) for key in ("gained","lost")}
    def success(c,v):
        return result[c][v]["gated_positive"]["joint_success"]
    criterion={v:all(success(c,v)>success(c,"column") for c in ("interior","double_noise"))
               and success("original",v)>=success("original","column") for v in ("spatial","adapted")}
    return {"conditions":result,"primary_criterion_met":criterion}


def main():
    p=argparse.ArgumentParser(description=__doc__)
    p.add_argument("root",type=Path);p.add_argument("output",type=Path)
    a=p.parse_args()
    studies={s:summarize(a.root/s,pairs) for s,pairs in STUDIES.items()}
    a.output.write_text(json.dumps({"studies":studies,"pooled":pooled(studies)},indent=2,allow_nan=False)+"\n")


if __name__=="__main__":
    main()
