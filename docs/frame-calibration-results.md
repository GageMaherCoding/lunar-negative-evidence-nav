# Detectability recalibration on actual rendered-frame detections

The [protocol](frame-calibration-protocol.md) separates the earlier actual-frame
seed (training) from a fresh seed 20270129 (evaluation). Both use the
unchanged resized camera adapter. Training uses 20 deduplicated Apollo
source frames; 12 contain fully visible map labels, yielding 156
label-frame observations (91 matched). All 20 frames contribute to
clutter estimation, including those with no complete visible label.
The fresh Apollo evaluation has 240 expected label-frame observations
(144 matched) across 12 frames with visible labels; King has 232
(120 matched) across eight frames. Labels overlap geographically,
so they do not constitute independent crater identities or sites.

## Predictive calibration

| Evaluation | Whole-tile size+incidence Brier | Frame-fit size+incidence Brier | Whole-tile log loss | Frame-fit log loss |
|---|---:|---:|---:|---:|
| Apollo new poses | 0.23761 | 0.21605 | 0.66779 | 0.62222 |
| King new poses | 0.21265 | 0.19875 | 0.61089 | 0.58642 |

The first predeclared criterion passes. The frame-fitted conditioned model
also improves Brier relative to the new size-only model on both groups
(Apollo 0.23141, King 0.20753). This is improved calibration under a
specific association definition, not validation of physical detector
probability estimates. All fitting/evaluation associations reuse
the exact same projection/matching routine as candidate scoring.

## Localization

| Hybrid method | Whole-tile fit | Actual-frame fit |
|---|---:|---:|
| Image only | 25/32 | 25/32 |
| Conditioned positive-first | 22/32 | 22/32 |
| Conditioned all-observation | 22/32 | 15/32 |
| Latent all-observation | 22/32 | 15/32 |
| Nominal count veto | 22/32 | 22/32 |

The second criterion fails: the new full conditioned model loses seven
joint successes versus its own positive-only baseline, and one on King
(8 to 7); neither model improves on the image-only result. All pose
proposals and matched/expected counts were verified identical between
calibrations. The new fit changes the clutter density from 0.00020294
to 0.00254949 per map pixel (12.56×), reflecting 445 unmatched frame
observations across the 20 training views. These unmatched detections
may include real craters absent from the minimum-size catalog; do not
call them verified false positives.

## Posthoc 2x2 diagnostic

| Detectability model | Clutter fit | Positive | All observations | Latent all | Nominal veto |
|---|---|---:|---:|---:|---:|
| Whole tile | Whole tile | 22 | 22 | 22 | 22 |
| Frame | Frame | 22 | 15 | 15 | 22 |
| Whole tile | Frame | 22 | 20 | 18 | 22 |
| Frame | Whole tile | 22 | 22 | 22 | 24 |

This diagnostic was defined only after the primary result. It suggests
that the increased clutter estimate contributes to the negative ranking
result and that model and clutter interact. It does not identify a
validated replacement clutter parameter. Do not select a model based
on these inspected cases and describe the same cases as held out.

Improved detector probability calibration alone is insufficient when the
catalog, correspondence process, and count likelihood are misspecified.
The next strong experiment would acquire independent geographic maps
with more complete labels and real camera-scale detector calibration,
then test association uncertainty and adaptive clutter using frozen
evaluation. In the meantime the full-likelihood negative evidence
hypothesis remains unsupported on actual frame detections.

## Reproduce

```sh
make build/frame_benchmark
./build/frame_benchmark data build/calibrated-frames export 20270129
../lunar-crater-illumination/.venv/bin/python scripts/infer_frame_detections.py \
  build/calibrated-frames --model-project ../lunar-crater-illumination
make frame-calibration
python3 scripts/summarize_frame_calibration.py build/calibrated-frames build/calibrated-frames/frame-calibration-summary.json
```

Recorded detector output is included for deterministic C++ replay:
```sh
make frame-calibration-replay
make frame-calibration-data-sanitize
```

[Labels](../results/frame-calibration/frame-calibration-labels.csv),
[coefficients](../results/frame-calibration/frame-calibration-models.csv),
[primary cases](../results/frame-calibration/frame-calibration-cases.csv),
[posthoc factorial cases](../results/frame-calibration/frame-calibration-factorial.csv),
and [summary](../results/frame-calibration/frame-calibration-summary.json).
