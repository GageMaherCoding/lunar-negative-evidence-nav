#!/usr/bin/env python3
"""Fit and test fixed, single-frame confidence models on recorded pose rows."""
import argparse
import json
import math
import statistics
from dataclasses import dataclass
from pathlib import Path
from summarize_fusion import PAIRS, load_table
from summarize_visibility import CONDITIONS as STRIP_CONDITIONS
from spatial_study import CONDITIONS as SPATIAL_CONDITIONS

MARCH=("holdout_march_368","holdout_march_370")
FEATURES={
    "base":("image_score","positive_score","matched","observed"),
    "absence":("image_score","positive_score","matched","observed","expected","missing_term"),
}
L2=.05
THRESHOLDS=(.5,.8,.9)


def feature(row,name):
    if name=="missing_term":
        return row["all_score"]-row["positive_score"]
    return row[name]


def sigmoid(x):
    if x>=0:
        return 1/(1+math.exp(-x))
    exp=math.exp(x)
    return exp/(1+exp)


@dataclass(frozen=True)
class Model:
    features: tuple
    means: tuple
    scales: tuple
    weights: tuple

    def logit(self,row):
        return self.weights[0]+sum(w*(feature(row,n)-mean)/scale
                   for w,n,mean,scale in zip(self.weights[1:],self.features,self.means,self.scales,strict=True))

    def predict(self,row):
        return sigmoid(self.logit(row))

    def record(self):
        return dict(features=self.features,means=self.means,scales=self.scales,weights=self.weights)


def fit(rows,names):
    if not rows or {r["joint_success"] for r in rows}!={0,1}:
        raise ValueError("Training requires both success and failure")
    columns=[[feature(r,n) for r in rows] for n in names]
    means=tuple(statistics.mean(c) for c in columns)
    scales=tuple(statistics.pstdev(c) or 1. for c in columns)
    x=[[1.]+[(feature(r,n)-m)/s for n,m,s in zip(names,means,scales,strict=True)] for r in rows]
    y=[r["joint_success"] for r in rows]
    weights=[0.]*(len(names)+1)
    step=1/(len(weights)/4+L2)
    for _ in range(10000):
        gradients=[0.]+[L2*w for w in weights[1:]]
        for vector,label in zip(x,y,strict=True):
            error=sigmoid(sum(a*b for a,b in zip(vector,weights,strict=True)))-label
            for j,value in enumerate(vector):
                gradients[j]+=error*value/len(rows)
        if max(map(abs,gradients))<1e-8:
            return Model(tuple(names),means,scales,tuple(weights))
        weights=[w-step*g for w,g in zip(weights,gradients,strict=True)]
    raise RuntimeError("Confidence fit failed to converge")


def metrics(rows,model):
    if not rows:
        raise ValueError("Empty evaluation")
    prediction=[model.predict(r) for r in rows]
    truth=[r["joint_success"] for r in rows]
    # Stable binary cross entropy directly from the logit, even at extreme scores.
    logits=[model.logit(r) for r in rows]
    result={"trials":len(rows),"correct":sum(truth),
            "brier":statistics.mean((p-y)**2 for p,y in zip(prediction,truth,strict=True)),
            "cross_entropy":statistics.mean(max(v,0)-v*y+math.log1p(math.exp(-abs(v)))
                for v,y in zip(logits,truth,strict=True)),
            "thresholds":{}}
    for threshold in THRESHOLDS:
        ca=sum(y==1 and p>=threshold for p,y in zip(prediction,truth,strict=True))
        wa=sum(y==0 and p>=threshold for p,y in zip(prediction,truth,strict=True))
        result["thresholds"][str(threshold)]={"correct_accepted":ca,"wrong_accepted":wa,
                "correct_refused":sum(truth)-ca,"wrong_refused":len(rows)-sum(truth)-wa}
    return result


def read_cases(folder,conditions,pairs):
    selected=[]
    for condition in conditions:
        table=load_table(folder/"adapted"/condition/"fusion-cases.csv",(condition,),pairs)
        selected.extend(table[p,s,t,condition,"gated_positive"] for p in pairs for s in "ab" for t in range(4))
    return selected


def analyze(root):
    train=read_cases(root/"visibility-aware-fusion",STRIP_CONDITIONS,PAIRS)
    march=read_cases(root/"second-geographic-visibility",STRIP_CONDITIONS,MARCH)
    spatial_h=read_cases(root/"spatial-visibility/highland_reiner",SPATIAL_CONDITIONS,PAIRS)
    spatial_m=read_cases(root/"spatial-visibility/march_impact",SPATIAL_CONDITIONS,MARCH)
    sets={"training":train,"march_blank_columns":march,"spatial_all":spatial_h+spatial_m,
          "spatial_highland_reiner":spatial_h,"spatial_march":spatial_m}
    model={name:fit(train,features) for name,features in FEATURES.items()}
    results={}
    for key,rows in sets.items():
        conditions=sorted({r["condition"] for r in rows})
        results[key]={"overall":{name:metrics(rows,m) for name,m in model.items()},
                      "by_condition":{c:{name:metrics([r for r in rows if r["condition"]==c],m)
                        for name,m in model.items()} for c in conditions}}
    def passes(test):
        base=results[test]["overall"]["base"]
        absence=results[test]["overall"]["absence"]
        return (absence["brier"]<base["brier"] and
                absence["thresholds"]["0.8"]["wrong_accepted"]<=base["thresholds"]["0.8"]["wrong_accepted"] and
                absence["thresholds"]["0.8"]["correct_accepted"]>=base["thresholds"]["0.8"]["correct_accepted"])
    return {"model":{name:m.record() for name,m in model.items()},"results":results,
            "primary_criterion_met":all(passes(t) for t in ("march_blank_columns","spatial_all"))}


def main():
    p=argparse.ArgumentParser(description=__doc__)
    p.add_argument("root",type=Path);p.add_argument("output",type=Path)
    a=p.parse_args()
    a.output.write_text(json.dumps(analyze(a.root),indent=2,allow_nan=False)+"\n")


if __name__=="__main__":
    main()
