#!/usr/bin/env python3
"""Validate paired stress cases and summarize prospective fallback policies."""
import argparse
import csv
import json
import math
from collections import defaultdict
from pathlib import Path
from statistics import median

PAIRS = ("controlled", "controlled_same_sun", "controlled_tile59", "controlled_king")
CONDITIONS = ("nominal", "thinned", "thinned_clutter")
METHODS = ("image", "geometry_fallback", "positive_fallback", "all_fallback",
           "latent_fallback", "nominal_veto", "latent_veto")
POSE = ("pred_x", "pred_y", "pred_roll", "pred_scale", "center_error_px",
        "roll_error_deg", "relative_scale_error", "joint_success")
METADATA = ("nominal_observed", "observed", "candidates", "oracle_joint", "image_joint",
            "positive_joint", "positive_expected", "positive_matched", "nominal_tail", "latent_tail")
TIMES = ("image_ms", "crater_ms", "gate_ms")


def close(a,b):
    return math.isclose(a,b,rel_tol=1e-8,abs_tol=1e-8)


def summarize(rows):
    return {
        "cases":len(rows), "joint_success":sum(int(r["joint_success"]) for r in rows),
        "image_only_joint":sum(int(r["image_joint"]) for r in rows),
        "crater_selected":sum(r["source"]=="crater" for r in rows),
        "fallback_no_candidates":sum(r["source"]=="no_candidates" for r in rows),
        "fallback_miss_veto":sum(r["source"]=="miss_veto" for r in rows),
        "helpful_veto":sum(r["source"]=="miss_veto" and r["positive_joint"]=="0" and r["image_joint"]=="1" for r in rows),
        "harmful_veto":sum(r["source"]=="miss_veto" and r["positive_joint"]=="1" and r["image_joint"]=="0" for r in rows),
        "median_center_px":median(float(r["center_error_px"]) for r in rows),
        "median_roll_deg":median(float(r["roll_error_deg"]) for r in rows),
        "median_relative_scale_error":median(float(r["relative_scale_error"]) for r in rows),
    }


def main():
    ap=argparse.ArgumentParser(description=__doc__)
    ap.add_argument("input",type=Path);ap.add_argument("outdir",type=Path)
    args=ap.parse_args();args.outdir.mkdir(parents=True,exist_ok=True)
    with args.input.open(newline="") as source:
        reader=csv.DictReader(source)
        fields=[f for f in reader.fieldnames if f not in TIMES]
        rows=list(reader)
    expected={(p,s,str(t),c,m) for p in PAIRS for s in "ab" for t in range(16)
              for c in CONDITIONS for m in METHODS}
    cases={}
    truths={}
    metadata={}
    timing={}
    groups=defaultdict(list)
    for r in rows:
        assert len(r)==32 and None not in r
        key=tuple(r[k] for k in ("pair","query_side","trial","condition","method"))
        assert key in expected and key not in cases
        cases[key]=r
        pair,side,trial,condition,method=key
        assert r["split"]==("transfer" if pair=="controlled_king" else "development")
        x,y,roll,scale=(float(r[k]) for k in ("true_x","true_y","true_roll","true_scale"))
        assert 80<=x<=176 and 80<=y<=176 and -27<=roll<=27 and .8<=scale<=1.2
        assert truths.setdefault(trial,(x,y,roll,scale))==(x,y,roll,scale)
        assert metadata.setdefault(key[:4],tuple(r[k] for k in METADATA))==tuple(r[k] for k in METADATA)
        times=tuple(float(r[k]) for k in TIMES)
        assert all(math.isfinite(v) and v>=0 for v in times)
        assert timing.setdefault(key[:4],times)==times
        nominal,obs,n,oracle,image_joint=(int(r[k]) for k in METADATA[:5])
        assert nominal>=0 and obs>=0 and n>=0 and oracle in (0,1) and oracle<=n and image_joint in (0,1)
        assert obs==nominal if condition=="nominal" else obs<=nominal+(3 if condition=="thinned_clutter" else 0)
        if n:
            pos,exp,mat=(int(r[k]) for k in METADATA[5:8])
            nominal_tail,latent_tail=(float(r[k]) for k in METADATA[8:])
            assert pos in (0,1) and pos<=oracle and 2<=mat<=min(exp,obs)
            assert 0<=nominal_tail<=latent_tail+1e-9 and latent_tail<=1
        else:
            assert all(r[k]=="" for k in METADATA[5:])
        reason=("image_only" if method=="image" else "no_candidates" if not n else
                "miss_veto" if method in ("nominal_veto","latent_veto") and
                float(r["nominal_tail" if method=="nominal_veto" else "latent_tail"])<.05 else "crater")
        assert r["source"]==reason
        px,py,pr,ps,center,angle,size=(float(r[k]) for k in POSE[:-1])
        assert 28<=px<=228 and 28<=py<=228 and -37.5<=pr<=37.5 and .625<=ps<=1.375
        extent=47.5*ps*(abs(math.cos(math.radians(pr)))+abs(math.sin(math.radians(pr))))
        assert px-extent>=-1e-8 and py-extent>=-1e-8 and px+extent<=255+1e-8 and py+extent<=255+1e-8
        assert close(center,math.hypot(px-x,py-y)) and close(angle,abs(math.remainder(pr-roll,360)))
        assert close(size,abs(ps-scale)/scale)
        assert r["joint_success"]==str(int(center<=4 and angle<=7.5 and size<=.125))
        groups[pair,condition,method].append(r)
        groups["all",condition,method].append(r)
    assert set(cases)==expected
    for key,r in cases.items():
        pair,side,trial,condition,method=key
        base=cases[pair,side,trial,"nominal","image"]
        image=cases[pair,side,trial,condition,"image"]
        pos=cases[pair,side,trial,condition,"positive_fallback"]
        assert tuple(image[k] for k in POSE)==tuple(base[k] for k in POSE)
        assert image["image_joint"]==image["joint_success"]
        assert r["nominal_observed"]==base["observed"]
        assert r["image_joint"]==image["joint_success"]
        if condition=="thinned_clutter":
            assert int(r["observed"])==3+int(cases[pair,side,trial,"thinned",method]["observed"])
        if r["source"]!="crater":
            assert tuple(r[k] for k in POSE)==tuple(image[k] for k in POSE)
        elif method in ("positive_fallback","nominal_veto","latent_veto"):
            assert tuple(r[k] for k in POSE)==tuple(pos[k] for k in POSE)
            assert r["joint_success"]==r["positive_joint"]
    summary={}
    for pair in (*PAIRS,"all"):
        summary[pair]={}
        for condition in CONDITIONS:
            geom=groups[pair,condition,"geometry_fallback"]
            summary[pair][condition]={
                "oracle_joint":sum(int(r["oracle_joint"]) for r in geom),
                "crater_available":sum(int(r["candidates"])>0 for r in geom),
                "median_observed":median(int(r["observed"]) for r in geom),
                "methods":{m:summarize(groups[pair,condition,m]) for m in METHODS}
            }
    with (args.outdir/"hybrid-cases.csv").open("w",newline="") as sink:
        w=csv.DictWriter(sink,fieldnames=fields,extrasaction="ignore",lineterminator="\n")
        w.writeheader();w.writerows(rows)
    (args.outdir/"hybrid-summary.json").write_text(json.dumps(summary,indent=2)+"\n")
    for index,label in enumerate(TIMES):
        print(label,"median",median(v[index] for v in timing.values()))


if __name__=="__main__":
    main()
