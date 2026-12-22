# Actual camera-frame inference pilot

The [protocol](frame-detector-protocol.md) uses 32 new camera poses from
the four inspected real lunar repeat-pass pairs. The C++ program renders
96x96 reflectance images; Python resizes them to the cached NASA–IBM
model's 256x256 input, applies the fixed percentile intensity transform,
and performs actual model inference. All localization and reranking are C++.

| Method | Transformed archived boxes | Actual frame detections |
|---|---:|---:|
| Image only | 25/32 | 25/32 |
| Geometry fallback | 28/32 | 14/32 |
| Conditioned positive fallback | 26/32 | 19/32 |
| Conditioned all fallback | 28/32 | 19/32 |
| Nominal count veto | 26/32 | 19/32 |
| Latent count veto | 26/32 | 19/32 |
| Crater proposal oracle | 24/32 | 24/32 |
| Crater candidate availability | 24/32 | 32/32 |
| Median observed circles | 5 | 22 |

The actual-frame oracle meets the stated >=20/32 target, but the
positive fallback fails the +3 target against imaging alone (19 vs 25).
Neither count veto activates. The sparse Apollo 59 tile illustrates
the chief failure: archived observations give no crater candidates and
fall back successfully in 6/8 cases; actual-frame detections produce
candidates in 8/8 but zero joint-correct candidates. The fallback rule
does not recognize that mismatch. Median actual circle count on that
tile is 34 despite sparse map labels. That is not a measured false-positive
count: the detector may see smaller or unlabeled craters.

The 96-to-256 upsampling changes apparent crater size and effective
detector resolution, while the catalog retains the original minimum
box size. The model was trained on native 256px chips; this adaptation
can contribute to a detector/map scale mismatch. The shared detection
model is also calibrated on archived whole-tile boxes, not this camera
input distribution. Thus more detections do not establish better
localization. Native-scale padding is a plausible diagnostic,
not a conclusion about the cause.

Actual CPU inference on the cached checkpoint ran roughly 0.6–1.2
seconds per frame after model load in this local run. The seed and hash
of each exported raster and detector input, model/config hashes,
software versions and recorded raw-output hashes are stored in
[provenance](../results/frame-detector-provenance.json).
The frozen [retained camera circles](../results/frame-observations.csv)
allow independent reproduction of the C++ ranks without using the
1.6 GB model. Raw detector JSONs remain local under build/frames.

## Reproduce

```sh
make frame-export
../lunar-crater-illumination/.venv/bin/python scripts/infer_frame_detections.py \
  build/frames --model-project ../lunar-crater-illumination
make frame-evaluate
python3 scripts/summarize_frame_detector.py build/frames build/frames/frame-summary.json
```

For deterministic recorded-circle replay without PyTorch:
```sh
make frame-reproduce
make frame-data-sanitize
```

[Case records](../results/frame-cases.csv) and
[summary](../results/frame-summary.json). Reproducibility of the
C++ replay is distinct from cross-platform bit-identical neural inference.
