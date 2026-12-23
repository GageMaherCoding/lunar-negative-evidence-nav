#!/usr/bin/env python3
"""Build an offline viewer using actual camera rasters and recorded estimates."""
import argparse
import csv
import json
import math
from pathlib import Path
import numpy as np
from build_inspector import display_png
from summarize_fusion import load_table, METHODS
from infer_frame_detections import spatial_mask
from summarize_visibility import CONDITIONS, VARIANTS
from spatial_study import CONDITIONS as SPATIAL_CONDITIONS, VARIANTS as SPATIAL_VARIANTS
from confidence_transfer_replay import load as load_confidence
from summarize_fusion import PAIRS

CONDITION_LABELS={"original":"Original","noise":"Noise added","occlusion":"Middle third blocked",
                  "interior":"Interior rectangle","double_noise":"Two rectangles + noise"}
VARIANT_LABELS={"ordinary":"Ordinary","visibility":"Visibility-aware, ordinary detector",
                "column":"Column mask + adapted detector","spatial":"Spatial mask, same detector",
                "adapted":"Visibility-aware, adapted detector"}
SPATIAL_LABELS={**VARIANT_LABELS,"adapted":"Spatial mask + adapted detector"}


def read_circles(path):
    rows={}
    with path.open(newline="") as source:
        for row in csv.DictReader(source):
            rows.setdefault(row["frame"],[]).append([float(row[k]) for k in ("x","y","diameter")])
    return rows


def raster(path):
    raw=path.read_bytes();header=b"P5\n96 96\n65535\n"
    if not raw.startswith(header) or len(raw)!=len(header)+96*96*2:
        raise ValueError("Bad frame raster")
    return np.frombuffer(raw[len(header):],dtype=">u2").reshape(96,96)


def retained(circles,valid):
    chosen=[]
    for circle in circles:
        x,y,d=circle
        left,right=math.floor(47.5+x-d/2),math.ceil(47.5+x+d/2)
        top,bottom=math.floor(47.5+y-d/2),math.ceil(47.5+y+d/2)
        if not (0<=left<=right<96 and 0<=top<=bottom<96):
            raise ValueError("Circle exceeds camera bounds")
        if valid[top:bottom+1,left:right+1].all():chosen.append(circle)
    return chosen


def dataset(title,data,study,recorded,spatial=False,models=None):
    metadata=json.loads((data/"holdout-provenance.json").read_text())
    pairs={p["name"]:{"m_per_px":p["geotransform"][1],"passes":{k:v["product_id"] for k,v in p["passes"].items()},
                       "maps":{s:display_png(data/p["name"]/f"{s}.pgm") for s in "ab"}} for p in metadata["tiles"]}
    names=tuple(pairs)
    conditions=SPATIAL_CONDITIONS if spatial else CONDITIONS
    variants=SPATIAL_VARIANTS if spatial else VARIANTS
    base="column" if spatial else "ordinary"
    frames={};rows={};circles={};mask={}
    for condition in conditions:
        frames[condition]={};mask[condition]={};rows[condition]={};circles[condition]={}
        valid={}
        for p in names:
            for side in "ab":
                for trial in range(4):
                    frame=f"{p}_{side}_{trial}"
                    path=study/base/condition/f"{frame}.pgm"
                    frames[condition][frame]=display_png(path,96,96)
                    image=raster(path)
                    columns=np.broadcast_to(np.any(image!=0,axis=0),image.shape)
                    surface=spatial_mask(image) if spatial else columns
                    valid[frame]={v:surface if spatial and v!="column" else columns for v in variants}
                    mask[condition][frame]={v:int(m.sum()) for v,m in valid[frame].items()}
        for variant in variants:
            table=load_table(recorded/variant/condition/"fusion-cases.csv",(condition,),names)
            source=recorded/(base if variant in ("visibility","spatial") else variant)/condition/"frame-observations.csv"
            detections=read_circles(source)
            by_frame={};used={}
            for p in names:
                for side in "ab":
                    for trial in range(4):
                        frame=f"{p}_{side}_{trial}"
                        raw=detections.get(frame,[])
                        chosen=raw if variant=="ordinary" else retained(raw,valid[frame][variant])
                        by_frame[frame]={m:table[p,side,trial,condition,m] for m in METHODS}
                        if len(chosen)!=by_frame[frame]["image"]["observed"]:
                            raise ValueError(f"Detector display count differs from navigation: {frame} {variant} {condition}")
                        used[frame]=chosen
            rows[condition][variant]=by_frame;circles[condition][variant]=used
    confidence={}
    if models:
        for c in conditions:
            confidence[c]={frame:{name:model.predict(methods["gated_positive"]) for name,model in models.items()}
                           for frame,methods in rows[c]["adapted"].items()}
    partition="Training cases (used to fit the confidence model)" if not spatial and set(names)==set(PAIRS) else "Held-out recorded cases (not used to fit the confidence model)"
    return {"confidence":confidence,"confidence_partition":partition,"title":title,"pairs":pairs,"frames":frames,"mask":mask,"rows":rows,"circles":circles,
            "spatial":spatial,"conditions":{c:CONDITION_LABELS[c] for c in conditions},
            "variants":{v:(SPATIAL_LABELS if spatial else VARIANT_LABELS)[v] for v in variants}}


def main():
    p=argparse.ArgumentParser(description=__doc__)
    p.add_argument("template",type=Path);p.add_argument("output",type=Path)
    p.add_argument("--study",nargs=4,action="append",metavar=("TITLE","DATA","REPLAY","RESULTS"),default=[])
    p.add_argument("--spatial-study",nargs=4,action="append",metavar=("TITLE","DATA","REPLAY","RESULTS"),default=[])
    p.add_argument("--confidence-summary",type=Path)
    a=p.parse_args()
    if not(a.study or a.spatial_study):p.error("Provide at least one study")
    models=load_confidence(a.confidence_summary) if a.confidence_summary else None
    payload=[dataset(title,Path(data),Path(study),Path(results),spatial,models)
             for studies,spatial in ((a.study,False),(a.spatial_study,True))
             for title,data,study,results in studies]
    template=a.template.read_text()
    if template.count("/*VISIBILITY_DATA*/")!=1:raise ValueError("Expected exactly one data marker")
    a.output.parent.mkdir(parents=True,exist_ok=True)
    a.output.write_text(template.replace("/*VISIBILITY_DATA*/",json.dumps(payload,separators=(",",":"),allow_nan=False).replace("<","\\u003c")))
    print(f"Visibility inspector: {a.output} ({a.output.stat().st_size:,} bytes)")


if __name__=="__main__":main()
