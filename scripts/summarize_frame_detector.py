#!/usr/bin/env python3
"""Validate paired frame-detector results and summarize real detector replay."""
import argparse
import csv
import hashlib
import json
import math
from collections import defaultdict
from pathlib import Path
from statistics import median

PAIRS=("controlled","controlled_same_sun","controlled_tile59","controlled_king")
SOURCES=("archived","frame")
METHODS=("image","geometry_fallback","positive_fallback","all_fallback","nominal_veto","latent_veto")
POSE=("pred_x","pred_y","pred_roll","pred_scale","center_error_px","roll_error_deg","relative_scale_error","joint_success")

def close(a,b):
    return math.isclose(a,b,abs_tol=1e-8,rel_tol=1e-8)

def summarize(rows, scales=None):
    result = {"cases":len(rows),"joint_success":sum(int(r["joint_success"]) for r in rows),
            "crater_selected":sum(r["source"]=="crater" for r in rows),
            "miss_veto":sum(r["source"]=="miss_veto" for r in rows),
            "no_candidate":sum(r["source"]=="no_candidates" for r in rows),
            "median_center_px":median(float(r["center_error_px"]) for r in rows)}
    if scales is not None:
        result["median_center_m"]=median(float(r["center_error_px"])*scales[r["pair"]] for r in rows)
    return result


def geographic_pairs(manifest):
    """Select transfer tiles by explicit name prefix; no development data enters metrics."""
    scales={}
    for line in manifest.read_text().splitlines():
        name,split,_,_,_,spacing=line.split("\t")
        if not name.startswith("holdout_"):continue
        scale=float(spacing)
        if split!="transfer" or name in scales or not math.isfinite(scale) or scale<=0:
            raise ValueError("Invalid holdout manifest")
        scales[name]=scale
    if not scales:raise ValueError("No holdout pairs")
    return scales


def paired_comparison(rows, baseline):
    key=lambda r: (r["pair"],r["query_side"],r["trial"])
    reference={key(r):int(r["joint_success"]) for r in baseline}
    proposed={key(r):int(r["joint_success"]) for r in rows}
    if reference.keys()!=proposed.keys() or len(reference)!=len(baseline) or len(proposed)!=len(rows):
        raise ValueError("Unpaired comparison")
    return {"gained":sum(proposed[k]>reference[k] for k in reference),
            "lost":sum(proposed[k]<reference[k] for k in reference)}

def main():
    p=argparse.ArgumentParser(description=__doc__)
    p.add_argument("directory",type=Path)
    p.add_argument("out",type=Path)
    p.add_argument("--holdout-manifest",type=Path)
    a=p.parse_args()
    scales=geographic_pairs(a.holdout_manifest) if a.holdout_manifest else None
    pairs=tuple(scales) if scales else PAIRS
    with (a.directory/"frame-cases.csv").open(newline="") as fp:
        reader=csv.DictReader(fp);rows=list(reader)
    expected={(p,s,str(i),o,m) for p in pairs for s in "ab" for i in range(4) for o in SOURCES for m in METHODS}
    index={};meta={};truths={};groups=defaultdict(list)
    observed=defaultdict(int)
    with (a.directory/"frame-observations.csv").open(newline="") as fp:
        for r in csv.DictReader(fp):
            x,y,d=(float(r[k]) for k in ("x","y","diameter"))
            assert d>0 and abs(x)+d/2+1<=47.5+1e-8 and abs(y)+d/2+1<=47.5+1e-8
            observed[r["frame"]]+=1
    provenance=a.directory/"frame-detector-provenance.json"
    if provenance.exists():
        detector=json.loads(provenance.read_text())
        assert len(detector["frames"])==8*len(pairs)
        assert set(observed)<=set(detector["frames"])
        for name,spec in detector["frames"].items():
            assert hashlib.sha256((a.directory/f"{name}.pgm").read_bytes()).hexdigest()==spec["pgm_sha256"]
            assert observed[name]==spec["retained"]
    for r in rows:
        assert len(r)==26 and None not in r
        key=tuple(r[k] for k in ("pair","query_side","trial","observation_source","method"))
        assert key in expected and key not in index
        index[key]=r
        pair,side,trial,source,method=key
        assert r["split"]==("transfer" if scales or pair=="controlled_king" else "development")
        x,y,roll,scale=(float(r[k]) for k in ("true_x","true_y","true_roll","true_scale"))
        assert 80<=x<=176 and 80<=y<=176 and -27<=roll<=27 and .8<=scale<=1.2
        assert truths.setdefault(trial,(x,y,roll,scale))==(x,y,roll,scale)
        fields=("observed","candidates","oracle_joint","positive_matched","positive_expected","nominal_tail","latent_tail")
        assert meta.setdefault(key[:4],tuple(r[k] for k in fields))==tuple(r[k] for k in fields)
        obs,n,oracle=(int(r[k]) for k in fields[:3])
        assert obs>=0 and n>=0 and oracle in (0,1) and oracle<=n
        if source=="frame":assert obs==observed[f"{pair}_{side}_{trial}"]
        if n:
            matched,exp=(int(r[k]) for k in fields[3:5])
            nt,lt=(float(r[k]) for k in fields[5:])
            assert 2<=matched<=min(obs,exp) and 0<=nt<=lt+1e-9 and lt<=1
        else:assert all(not r[k] for k in fields[3:])
        reason=("image_only" if method=="image" else "no_candidates" if not n else
                "miss_veto" if method in ("nominal_veto","latent_veto") and
                float(r["nominal_tail" if method=="nominal_veto" else "latent_tail"])<.05 else "crater")
        assert r["source"]==reason
        px,py,pr,ps,center,angle,relative=(float(r[k]) for k in POSE[:-1])
        assert 28<=px<=228 and 28<=py<=228 and -37.5<=pr<=37.5 and .625<=ps<=1.375
        extent=47.5*ps*(abs(math.cos(math.radians(pr)))+abs(math.sin(math.radians(pr))))
        assert px-extent>=-1e-8 and py-extent>=-1e-8 and px+extent<=255+1e-8 and py+extent<=255+1e-8
        assert close(center,math.hypot(px-x,py-y)) and close(angle,abs(math.remainder(pr-roll,360)))
        assert close(relative,abs(ps-scale)/scale)
        assert r["joint_success"]==str(int(center<=4 and angle<=7.5 and relative<=.125))
        groups[pair,source,method].append(r);groups["all",source,method].append(r)
    assert set(index)==expected
    for key,r in index.items():
        pair,side,trial,source,method=key
        image=index[pair,side,trial,"archived","image"]
        positive=index[pair,side,trial,source,"positive_fallback"]
        if r["source"]!="crater":
            assert tuple(r[k] for k in POSE)==tuple(image[k] for k in POSE)
        elif method in ("nominal_veto","latent_veto"):
            assert tuple(r[k] for k in POSE)==tuple(positive[k] for k in POSE)
        if r["source"]=="crater":assert int(r["joint_success"])<=int(r["oracle_joint"])
    summary={}
    if scales:
        for pair in pairs:
            site=pair.rsplit("_",1)[0]
            for source in SOURCES:
                for method in METHODS:
                    groups[site,source,method].extend(groups[pair,source,method])
    site_groups=tuple(dict.fromkeys(pair.rsplit("_",1)[0] for pair in pairs)) if scales else ()
    for pair in (*pairs,*site_groups,"all"):
        summary[pair]={}
        for source in SOURCES:
            geom=groups[pair,source,"geometry_fallback"]
            summary[pair][source]={"median_observed":median(int(r["observed"]) for r in geom),
                                  "oracle_joint":sum(int(r["oracle_joint"]) for r in geom),
                                  "candidate_available":sum(int(r["candidates"])>0 for r in geom),
                                  "methods":{m:summarize(groups[pair,source,m],scales) for m in METHODS}}
            if scales:
                summary[pair][source]["paired_comparisons"]={m:{
                    "vs_positive":paired_comparison(groups[pair,source,m],groups[pair,source,"positive_fallback"]),
                    "vs_image":paired_comparison(groups[pair,source,m],groups[pair,source,"image"]),
                } for m in METHODS}
    a.out.write_text(json.dumps(summary,indent=2)+"\n")

if __name__=="__main__":
    main()
