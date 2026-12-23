#!/usr/bin/env python3
"""Export frozen confidence coefficients and verify C++ predictions against Python."""
import argparse
import csv
import json
from pathlib import Path
from calibrated_confidence import Model

def load(path):
    values=json.loads(path.read_text())["model"]
    return {k:Model(tuple(v["features"]),tuple(v["means"]),tuple(v["scales"]),tuple(v["weights"]))
            for k,v in values.items()}


def export(models,path):
    with path.open("w") as sink:
        for name,model in models.items():
            sink.write(f"{name}\t{len(model.features)}\t{model.weights[0]:.17g}\n")
            for feature,mean,scale,w in zip(model.features,model.means,model.scales,model.weights[1:],strict=True):
                sink.write(f"{feature}\t{mean:.17g}\t{scale:.17g}\t{w:.17g}\n")


def verify(models,root,archive,conditions):
    checked=0
    for c in conditions:
        with (archive/"adapted"/c/"fusion-cases.csv").open(newline="") as source:
            expected={}
            for row in csv.DictReader(source):
                if row["method"]!="gated_positive":continue
                key=row["pair"],row["query_side"],row["trial"],row["condition"]
                values={k:float(row[k]) for k in ("image_score","positive_score","all_score","matched","observed","expected")}
                for name,m in models.items():
                    expected[key+(name,)]=(m.predict(values),int(row["joint_success"]))
        with (root/"adapted"/c/"confidence-cases.csv").open(newline="") as source:
            for row in csv.DictReader(source):
                key=tuple(row[k] for k in ("pair","query_side","trial","condition","model"))
                if key not in expected:raise ValueError("Unexpected confidence result")
                probability,truth=expected.pop(key)
                p=float(row["probability"])
                if abs(p-probability)>2e-9 or int(row["joint_success"])!=truth or int(row["accepted"])!=int(probability>=.8):
                    raise ValueError(f"Confidence prediction disagrees: {key}")
                checked+=1
        if expected:raise ValueError("Missing confidence results")
    return checked


def main():
    p=argparse.ArgumentParser(description=__doc__)
    p.add_argument("summary",type=Path);p.add_argument("model_file",type=Path)
    p.add_argument("--study",nargs="+",action="append",default=[],metavar="ROOT ARCHIVE CONDITION...")
    a=p.parse_args()
    models=load(a.summary)
    export(models,a.model_file)
    count=sum(verify(models,Path(root),Path(archive),conditions) for root,archive,*conditions in a.study)
    if a.study:print(f"Confidence prediction comparisons: {count}")


if __name__=="__main__":
    main()
