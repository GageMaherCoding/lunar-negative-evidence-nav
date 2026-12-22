#!/usr/bin/env python3
"""Audit frame-calibration labels and paired ranking experiments."""
import argparse
import csv
import hashlib
import json
import math
from collections import defaultdict
from pathlib import Path
from statistics import mean

PAIRS=("controlled","controlled_same_sun","controlled_tile59","controlled_king")
MODELS=("constant","size","conditioned")
METHODS=("image","positive_fallback","all_fallback","latent_fallback","nominal_veto")
POSE=("pred_x","pred_y","pred_roll","pred_scale","center_error_px","roll_error_deg","relative_scale_error","joint_success")

def read(path):
    with path.open(newline="") as f:return list(csv.DictReader(f))

def close(a,b):return math.isclose(a,b,abs_tol=1e-8,rel_tol=1e-8)

def probability(row,d,inc):
    z=float(row["intercept"])+float(row["size_coefficient"])*math.log2(d/10)+float(row["incidence_coefficient"])*math.cos(math.radians(inc))
    return 1/(1+math.exp(-z))

def rank_summary(rows,observations,fit_names):
    expected={(pair,side,str(trial),fit,method) for pair in PAIRS for side in "ab" for trial in range(4) for fit in fit_names for method in METHODS}
    index={};truths={};meta={};groups=defaultdict(list)
    for r in rows:
        assert len(r)==26 and None not in r
        key=tuple(r[k] for k in ("pair","query_side","trial","fit","method"))
        assert key in expected and key not in index
        index[key]=r
        pair,side,trial,fit,method=key
        assert r["split"]==("transfer" if pair=="controlled_king" else "development")
        x,y,roll,scale=(float(r[k]) for k in ("true_x","true_y","true_roll","true_scale"))
        assert 80<=x<=176 and 80<=y<=176 and -27<=roll<=27 and .8<=scale<=1.2
        assert truths.setdefault(trial,(x,y,roll,scale))==(x,y,roll,scale)
        fields=("observed","candidates","oracle_joint")
        assert meta.setdefault(key[:3],tuple(r[k] for k in fields))==tuple(r[k] for k in fields)
        obs,n,oracle=(int(r[k]) for k in fields)
        assert obs==observations[f"{pair}_{side}_{trial}"] and n>=0 and oracle in (0,1) and oracle<=n
        if n:
            matched,exp=(int(r[k]) for k in ("positive_matched","positive_expected"))
            nt,lt=(float(r[k]) for k in ("nominal_tail","latent_tail"))
            assert 2<=matched<=min(obs,exp) and 0<=nt<=lt+1e-9 and lt<=1
        else:assert all(not r[k] for k in ("positive_matched","positive_expected","nominal_tail","latent_tail"))
        reason=("image_only" if method=="image" else "no_candidates" if not n else
                "miss_veto" if method=="nominal_veto" and float(r["nominal_tail"])<.05 else "crater")
        assert r["source"]==reason
        px,py,pr,ps,center,angle,relative=(float(r[k]) for k in POSE[:-1])
        assert 28<=px<=228 and 28<=py<=228 and -37.5<=pr<=37.5 and .625<=ps<=1.375
        extent=47.5*ps*(abs(math.cos(math.radians(pr)))+abs(math.sin(math.radians(pr))))
        assert px-extent>=-1e-8 and py-extent>=-1e-8 and px+extent<=255+1e-8 and py+extent<=255+1e-8
        assert close(center,math.hypot(px-x,py-y)) and close(angle,abs(math.remainder(pr-roll,360))) and close(relative,abs(ps-scale)/scale)
        assert r["joint_success"]==str(int(center<=4 and angle<=7.5 and relative<=.125))
        if reason=="crater":assert int(r["joint_success"])<=oracle
        groups[pair,fit,method].append(r);groups["all",fit,method].append(r)
    assert set(index)==expected
    for key,r in index.items():
        pair,side,trial,fit,method=key
        image=index[pair,side,trial,fit_names[0],"image"]
        positive=index[pair,side,trial,fit,"positive_fallback"]
        if r["source"]!="crater":assert tuple(r[k] for k in POSE)==tuple(image[k] for k in POSE)
        elif method=="nominal_veto":assert tuple(r[k] for k in POSE)==tuple(positive[k] for k in POSE)
    return {p:{f:{m:{"cases":len(groups[p,f,m]),"joint_success":sum(int(r["joint_success"]) for r in groups[p,f,m]),
                    "vetoes":sum(r["source"]=="miss_veto" for r in groups[p,f,m])}
                    for m in METHODS} for f in fit_names} for p in (*PAIRS,"all")}

def main():
    p=argparse.ArgumentParser(description=__doc__)
    p.add_argument("directory",type=Path);p.add_argument("out",type=Path)
    a=p.parse_args()
    observations=defaultdict(int)
    for r in read(a.directory/"frame-observations.csv"):observations[r["frame"]]+=1
    provenance=json.loads((a.directory/"frame-detector-provenance.json").read_text())
    assert len(provenance["frames"])==32 and set(observations)<=set(provenance["frames"])
    for name,spec in provenance["frames"].items():
        assert hashlib.sha256((a.directory/f"{name}.pgm").read_bytes()).hexdigest()==spec["pgm_sha256"]
        assert observations[name]==spec["retained"]
    models=read(a.directory/"frame-calibration-models.csv")
    by_model={(r["fit"],r["model"]):r for r in models}
    assert len(by_model)==6 and set(by_model)=={(f,m) for f in ("whole_tile","frame") for m in MODELS}
    labels=read(a.directory/"frame-calibration-labels.csv")
    seen=set(); groups=defaultdict(list); frames=defaultdict(set)
    for r in labels:
        key=tuple(r[k] for k in ("dataset","image_id","pass_id","trial","label_id"))
        assert key not in seen;seen.add(key)
        assert r["dataset"] in ("train","test") and r["split"] in ("development","transfer")
        if r["dataset"]=="train":assert r["split"]=="development"
        d,inc,y=float(r["diameter_px"]),float(r["incidence_deg"]),int(r["detected"])
        assert d>0 and 0<=inc<=180 and y in (0,1)
        for prefix,fit in (("old","whole_tile"),("new","frame")):
            for m in MODELS:
                prob=float(r[prefix+"_"+m])
                assert 0<prob<1 and close(prob,probability(by_model[fit,m],d,inc))
        group=(r["dataset"],r["split"]);groups[group].append(r);frames[group].add(key[1:4])
    calibration={}
    for group,data in groups.items():
        name="_".join(group)
        calibration[name]={"label_frame_observations":len(data),"detected":sum(int(r["detected"]) for r in data),
                           "frames_with_visible_labels":len(frames[group]),
                           "models":{prefix+"_"+m:{
                               "brier":mean((float(r[prefix+"_"+m])-int(r["detected"]))**2 for r in data),
                               "log_loss":mean(-math.log(float(r[prefix+"_"+m]) if r["detected"]=="1" else 1-float(r[prefix+"_"+m])) for r in data)}
                               for prefix in ("old","new") for m in MODELS}}
    assert int(by_model["frame","conditioned"]["training_samples"])==calibration["train_development"]["label_frame_observations"]
    assert int(by_model["frame","conditioned"]["training_units"])==20
    primary=rank_summary(read(a.directory/"frame-calibration-cases.csv"),observations,("whole_tile","frame"))
    diagnostic=rank_summary(read(a.directory/"frame-calibration-factorial.csv"),observations,("old_p_frame_clutter","frame_p_old_clutter"))
    a.out.write_text(json.dumps({"calibration":calibration,"primary":primary,"posthoc":diagnostic},indent=2)+"\n")

if __name__=="__main__":main()
