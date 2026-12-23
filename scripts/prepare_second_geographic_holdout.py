#!/usr/bin/env python3
"""Acquire two new navigation sites strictly from frozen metadata rules."""
import argparse
from concurrent.futures import ThreadPoolExecutor
import html
import json
from pathlib import Path
import re
import shutil
import sys

import numpy as np
from audit_geographic_registration import choose, score_offsets, shift_catalog, VALIDATE, OFFSETS, read_pgm
from prepare_geographic_holdout import integrate_grid, contrast_chip
from export_repeat_pairs import sha256, write_catalog, write_detections, write_pgm, THRESHOLD

SITES = (("holdout_a15_3", 3, "E009S3481", "M1308402325L", "val"),
         ("holdout_march_368", 368, "E207N3357", "M1127284564L", "train"),
         ("holdout_march_370", 370, "E207N3357", "M1277909539L", "train"))


def projection(scene):
    return scene.projection_latitude_deg, scene.projection_longitude_deg, scene.projection_radius_km


def covers(scene, x, y, margin):
    return (x.min()-margin >= scene.left_m+scene.resolution_m/2 and
            x.max()+margin <= scene.left_m+(scene.width-1.5)*scene.resolution_m and
            y.min()-margin >= scene.top_m-(scene.height-1.5)*scene.resolution_m and
            y.max()+margin <= scene.top_m-scene.resolution_m/2)


def candidates(site_page, source_pid):
    from prepare_apollo_pair import download
    page=download(site_page).decode()
    match=re.search("data-photometric-image='(.*?)'>",page)
    if not match:
        raise ValueError("Missing archive observation metadata")
    observations={r["image"]: {"signed_incidence_deg":float(r["incidence_angle"]),
                               "emission_deg":float(r["emission_angle"]),"phase_deg":float(r["phase_angle"])}
                  for r in json.loads(html.unescape(match[1]))}
    source=observations[source_pid]
    polarity=source["signed_incidence_deg"]
    eligible=[pid for pid,r in observations.items() if r["signed_incidence_deg"]*polarity<0 and
              15<=r["phase_deg"]<=65 and 0<=r["emission_deg"]<=30]
    eligible.sort(key=lambda pid:(abs(abs(observations[pid]["signed_incidence_deg"])-abs(polarity)),observations[pid]["emission_deg"],pid))
    return observations,eligible[:15]


def finite_pass(scene,x,y,spacing,source=False):
    if source:
        iof=scene.sample_band(0,x,y)
        incidence=scene.sample_band(3,x,y)
    else:
        iof=integrate_grid(scene,0,x,y,spacing)
        incidence=integrate_grid(scene,3,x,y,spacing)
    if not np.isfinite(iof).all() or not np.isfinite(incidence).all() or not ((0<=iof)&(iof<=1)).all() or not ((0<=incidence)&(incidence<=180)).all():
        raise ValueError("Incomplete finite reflectance/incidence coverage")
    return iof,incidence


def audit(reference,raster):
    scores=score_offsets(reference,raster)
    report=choose(scores)
    test=np.median(scores[:,VALIDATE],axis=1)
    report["zero_gap_from_validation_best"]=float(test.max()-test[OFFSETS.index((0,0))])
    report["accepted_alignment"]=report["verified"] or report["zero_gap_from_validation_best"]<=.01
    return report


def acquire(spec,dest,reference_root):
    from prepare_apollo_pair import DATASET, SITE_PAGE, FlightPass
    from prepare_controlled_pair import read_label_chip
    name,tile,region,source_pid,split=spec
    label_url=f"{DATASET}/annotations_{split}.json"
    image,labels,_,reference=read_label_chip(tile,label_url)
    if Path(image["source_image"]).stem!=f"NAC_PHO_{region}_{source_pid}":
        raise ValueError("Unexpected label product")
    left,dx,rx,top,ry,dy=image["geotransform"]
    if rx or ry or dx<=0 or not np.isclose(dx,-dy) or (image["width"],image["height"])!=(256,256):
        raise ValueError("Expected square unrotated standard grid")
    if not np.isfinite(reference).all() or np.any(reference==image["nodata"]):
        raise ValueError("Label-source raster contains invalid pixels")
    x=left+(np.arange(256)+.5)*dx
    y=top+(np.arange(256)+.5)*dy
    page=f"{SITE_PAGE.rsplit('/',1)[0]}/NAC_PHO_{region}"
    angles,order=candidates(page,source_pid)
    print(name,"metadata candidates",order,flush=True)
    source=FlightPass.load(source_pid,region)
    iof,incidence=finite_pass(source,x,y,dx,source=True)
    corr=float(np.corrcoef(reference.ravel(),iof.ravel())[0,1])
    if not np.isfinite(corr) or corr<.95:
        raise ValueError(f"Label-source correlation {corr}")
    folder=dest/name
    folder.mkdir(parents=True,exist_ok=True)
    metadata={"name":name,"tile_id":tile,"split":f"SomBench {split}; navigation transfer",
              "label_url":label_url,"reference_url":f"{DATASET}/{image['file_name']}","archive_site":page,
              "geotransform":image["geotransform"],"label_source_pearson_r":corr,"candidate_order":order,"rejected":[],"passes":{}}
    def save(side,scene,data,inc):
        write_pgm(folder/f"{side}.pgm",data)
        count=write_catalog(folder/f"{side}_catalog.tsv",labels,inc)
        np.save(folder/f"{side}_input.npy",contrast_chip(data),allow_pickle=False)
        r=audit(reference,read_pgm(folder/f"{side}.pgm"))
        metadata["passes"][side]={**vars(scene),"archive_angles":angles[scene.product_id.rsplit('_',1)[-1]],"catalog_count":count,"alignment":r}
        return r["accepted_alignment"]
    if not save("a",source,iof,incidence):
        raise ValueError("Source alignment did not pass frozen audit")
    for pid in order:
        try:
            scene=FlightPass.load(pid,region)
            if projection(scene)!=projection(source) or not covers(scene,x,y,6*dx):
                raise ValueError("Header grid/projection coverage failed")
            data,inc=finite_pass(scene,x,y,dx)
        except ValueError as error:
            metadata["rejected"].append({"pass":pid,"reason":str(error)})
            print(name,"reject",pid,str(error),flush=True)
            continue
        # Archive alignment failure must not lead to picking another pass.
        accepted=save("b",scene,data,inc)
        print(name,pid,"alignment",metadata["passes"]["b"]["alignment"],flush=True)
        if not accepted:
            metadata["failure"]="First coverage-verified repeat pass failed frozen alignment audit"
            break
        np.save(reference_root/f"{name}.npy",reference,allow_pickle=False)
        return "\t".join([name,"transfer",str(tile),source_pid,pid,str(dx)]),metadata
    metadata.setdefault("failure","No coverage-verified repeat pass")
    return None,metadata


def main():
    parser=argparse.ArgumentParser(description=__doc__)
    parser.add_argument("model_project",type=Path)
    parser.add_argument("development_data",type=Path)
    parser.add_argument("output",type=Path)
    args=parser.parse_args()
    model=args.model_project.resolve()
    sys.path.insert(0,str(model));sys.path.insert(0,str(model/"scripts"))
    nominal=args.output/"nominal";aligned=args.output/"aligned";reference=args.output/"reference"
    nominal.mkdir(parents=True,exist_ok=True);reference.mkdir(parents=True,exist_ok=True)
    lines=[]
    for row in (args.development_data/"manifest.tsv").read_text().splitlines():
        name,split,*_=row.split("\t")
        if split=="development":
            shutil.copytree(args.development_data/name,nominal/name,dirs_exist_ok=True)
            lines.append(row)
    successful=[];failures={};all_records=[]
    with ThreadPoolExecutor(max_workers=2) as pool:
        jobs=[(spec,pool.submit(acquire,spec,nominal,reference)) for spec in SITES]
        for spec,job in jobs:
            try:
                row,meta=job.result();all_records.append(meta)
                if row:successful.append((row,meta))
                else:failures[spec[0]]=meta["failure"]
            except (ValueError, OSError, KeyError, RuntimeError) as error:
                failures[spec[0]]=f"{type(error).__name__}: {error}"
                print("FAILED",spec[0],failures[spec[0]],flush=True)
    provenance={"confidence_threshold":THRESHOLD,"tiles":[],"acquisition_records":all_records,"acquisition_failures":failures}
    if successful:
        import os
        os.environ["HF_HUB_OFFLINE"]="1"
        os.environ.setdefault("HF_HOME",str(model/"work/huggingface"));os.environ.setdefault("MPLCONFIGDIR",str(model/"work/matplotlib"))
        import torch
        from infer_nac import load_model,detect
        torch.set_num_threads(4)
        checkpoint=model/"work/model/NAC_ni_lfm_ps8_s44.ckpt";config=model/"work/model/backbone.yaml"
        detector=load_model(checkpoint,config)
        provenance["detector"]={"checkpoint_sha256":sha256(checkpoint),"backbone_config_sha256":sha256(config),"torch":str(torch.__version__)}
        for row,meta in successful:
            name=meta["name"];folder=nominal/name
            for side in "ab":
                count=write_detections(folder/f"{side}_detections.tsv",detect(detector,np.load(folder/f"{side}_input.npy",allow_pickle=False)))
                meta["passes"][side]["filtered_detections"]=count
            lines.append(row);provenance["tiles"].append(meta)
    (nominal/"manifest.tsv").write_text("\n".join(lines)+"\n")
    (nominal/"holdout-provenance.json").write_text(json.dumps(provenance,indent=2,allow_nan=False)+"\n")
    if not successful:raise SystemExit("No independently aligned geographic tiles verified")
    shutil.copytree(nominal,aligned,dirs_exist_ok=True)
    for _,meta in successful:
        for side in "ab":
            shift_catalog(aligned/meta["name"]/f"{side}_catalog.tsv",meta["passes"][side]["alignment"]["applied_xy"])
    print("Verified tiles",[r[1]["name"] for r in successful],flush=True)


if __name__=="__main__":main()
