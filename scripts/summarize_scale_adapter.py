#!/usr/bin/env python3
"""Check that the native and resized detector runs use exactly paired images."""
import argparse
import csv
import json
from pathlib import Path

def read_rows(path):
    with path.open(newline="") as source:
        return list(csv.DictReader(source))

def main():
    p=argparse.ArgumentParser(description=__doc__)
    p.add_argument("resized",type=Path);p.add_argument("native",type=Path);p.add_argument("output",type=Path)
    a=p.parse_args()
    rmeta=json.loads((a.resized/"frame-detector-provenance.json").read_text())
    nmeta=json.loads((a.native/"frame-detector-provenance.json").read_text())
    assert rmeta["adapter"]=="resize" and nmeta["adapter"]=="native_pad"
    for k in ("checkpoint_sha256","backbone_config_sha256","confidence_threshold","target_dn","torch_version","numpy_version"):
        assert rmeta[k]==nmeta[k]
    assert rmeta["frames"].keys()==nmeta["frames"].keys()
    for name in rmeta["frames"]:
        assert rmeta["frames"][name]["pgm_sha256"]==nmeta["frames"][name]["pgm_sha256"],name
    rrows=read_rows(a.resized/"frame-cases.csv")
    nrows=read_rows(a.native/"frame-cases.csv")
    assert len(rrows)==len(nrows)==384
    for r,n in zip(rrows,nrows,strict=True):
        for k in ("pair","query_side","trial","observation_source","method","true_x","true_y","true_roll","true_scale"):
            assert r[k]==n[k],k
        if r["observation_source"]=="archived":assert r==n
        if r["method"]=="image":
            for k in ("pred_x","pred_y","pred_roll","pred_scale","joint_success"):assert r[k]==n[k]
    summary={"resized":json.loads((a.resized/"frame-summary.json").read_text()),
             "native":json.loads((a.native/"frame-summary.json").read_text())}
    a.output.write_text(json.dumps(summary,indent=2)+"\n")

if __name__=="__main__":
    main()
