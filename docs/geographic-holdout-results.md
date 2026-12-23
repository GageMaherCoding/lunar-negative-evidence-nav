# Geographic testing and map-alignment diagnosis

## Why this experiment matters

All preceding camera navigation experiments reused four image pairs from
Apollo 17 and King Ejecta. We tested whether the existing navigation pipeline
transfers to geographically distinct terrain without refitting the navigation
models. We then investigated a surprising failure using independently
measured image alignment.

![Measured results before and after aligning crater labels to the alternate photos](../results/geographic-alignment/registration-results.png)

## 1. Verified new locations

The [frozen geographic protocol](geographic-holdout-protocol.md) selected four
standard tiles from three unused regions in the official SomBench test split.
Three tiles passed the required data checks, with **full finite coverage of
both repeat photographs**. The initial acquisition attempts failed; the
coverage-based replacement pass options were frozen before running any
navigation evaluation. March 17 Impact remained unavailable under the frozen
full-coverage condition. We keep that acquisition failure separate from a
navigation failure.

| Map | Geographic region | Map spacing | Complete mapped craters | Camera trials |
| --- | --- | ---: | ---: | ---: |
| 199 | Highland Photom | 1.1 m/pixel | 103 | 8 |
| 214 | Highland Photom | 1.1 m/pixel | 113 | 8 |
| 401 | Reiner Gamma | 2.7 m/pixel | 26 | 8 |

These are two independent geographic regions for the navigation development,
not three independent sites. Highland's two tiles are nonoverlapping corners
of the same labeled study box. The upstream detector may have been trained on
other boxes at these sites; geographic novelty is for the navigation system,
not the detector. Each trial uses a generated 96 × 96 camera view of a real
repeat-pass photograph. Four deterministic camera poses in each direction
are reused across maps. A correct pose requires center error ≤4 map pixels
(4.4 m at Highland, 10.8 m at Reiner), rotation error ≤7.5°, and relative
scale error ≤12.5%, all simultaneously. We do not claim equally strict
physical errors at different map resolutions.

## 2. Original geographic evaluation (seed 20270203)

The five previously used Apollo development passes (456 detection-label
samples) were the **only** sources for fitting the existing probability
models. We ran the released crater detector on all 24 newly rendered frames,
with the prior image adapter and confidence threshold. We did not refit it
on the holdout.

| Method | Highland 199 | Highland 214 | Reiner 401 | Total |
| --- | ---: | ---: | ---: | ---: |
| Image only | 8/8 | 6/8 | 6/8 | **20/24** |
| Crater geometry, with image fallback | 0/8 | 0/8 | 0/8 | 0/24 |
| Detected craters only | 0/8 | 0/8 | 0/8 | 0/24 |
| Including missing craters | 0/8 | 0/8 | 0/8 | 0/24 |
| Missing-crater count veto | 0/8 | 1/8 | 0/8 | 1/24 |
| Shared reliability count veto | 0/8 | 0/8 | 0/8 | 0/24 |

The image-only approach was substantially stronger. The predeclared
negative-evidence criterion failed. Fifteen frames had at least one
joint-correct crater candidate; the candidate set was not empty on any
frame, but the crater ranking failed to select the correct one. The
whole-tile detection control also recovered 0/24 using the detected-crater
ranker. The errors were not simply caused by running the detector on cropped
frames. On Highland 199, all eight detected-crater estimates met the rotation
and scale tolerances but missed the center tolerance.

## 3. Independent label-map alignment diagnosis

All six repeat rasters used nominal archive coordinates because the
earlier image landmark test had failed to independently verify their
alignment to the exact label source. Two repeat rasters can agree with
one another while both are shifted relative to a third, annotated source
raster. This matters for the crater method, which relies on the coordinates
of mapped labels.

The exploratory [alignment protocol](geographic-registration-diagnostic-protocol.md)
was fixed after observing the above failures and before measuring new
offsets. The audit compared image gradient directions (how brightness
changes horizontally and vertically) with the actual labeled-source
image. It did **not** fit offsets to the known camera positions, crater
detector output, or navigation success. Eight spatial blocks selected the
shift, and eight different blocks independently tested it.

| Map, side | Measured shift (x, y) pixels | Validation score before → after |
| --- | ---: | ---: |
| Highland 199 A | (8, 0) | 0.410 → 0.706 |
| Highland 199 B | (8, 0) | 0.408 → 0.670 |
| Highland 214 A | (6, 0) | 0.462 → 0.838 |
| Highland 214 B | (6, 0) | 0.473 → 0.740 |
| Reiner 401 A | (7, 1) | 0.431 → 0.534 |
| Reiner 401 B | (7, 0) | 0.428 → 0.474 |

All passed the frozen validation criteria, and the independent optimizing
offsets differed by at most 1.42 pixels. We then translated only the
corresponding map catalog boxes into each alternate image coordinate frame,
dropping boxes outside the tile. No camera frames, detections, image
estimates, calibration or scoring thresholds were changed. Per-box incidence
was kept unchanged to isolate the geometric effect.

| Method | Nominal catalog | Image-aligned catalog |
| --- | ---: | ---: |
| Image only | 20/24 | 20/24 |
| Crater geometry fallback | 0/24 | 12/24 |
| Detected craters only | 0/24 | 16/24 |
| Including missing craters | 0/24 | 19/24 |
| Missing-crater count veto | 1/24 | 17/24 |
| Shared reliability count veto | 0/24 | 16/24 |

Correct crater candidate availability improved from 15 to 22 frames. The
detected-crater method gained 16 successes and lost none; the full
negative-evidence method gained 19 and lost none relative to its own nominal
baseline. With alignment, the latter gained three and lost none versus the
detected-crater-only method, but gained two and lost three relative to image
matching. **This is an exploratory diagnosis on the inspected geographic
test set**, not independent validation of the negative-evidence method.

## 4. Fresh camera poses (seed 20270204)

The alignment offsets were frozen before sampling another 24 camera poses on
the same three tiles. The detector was run on the new frames (not replayed
from the first test). Both treatments were evaluated with identical frame
observations; image-only results were verified byte-for-byte equivalent in
the matched output fields.

| Method | Nominal catalog | Image-aligned catalog |
| --- | ---: | ---: |
| Image only | 22/24 | **22/24** |
| Crater geometry fallback | 0/24 | 19/24 |
| Detected craters only | 0/24 | 20/24 |
| Including missing craters | 0/24 | 19/24 |
| Missing-crater count veto | 0/24 | 20/24 |
| Shared reliability count veto | 0/24 | 20/24 |

The corrected detected-crater method held all 16 Highland poses and four
of eight Reiner poses. Correct candidate availability rose from 18 to 22.
The corrected missing-crater method lost one and gained zero versus the
detected-crater-only method, and was still below image-only. Therefore the
fresh-pose negative-evidence criterion also failed. The strongest new finding
is that independently verified label-map alignment materially affects the
crater method. Generalization of this alignment intervention to completely
new sites remains to be tested.

## 5. Reproduce and inspect

The compact [attributed data fixture](../results/geographic-holdout/DATA-SOURCES.md)
contains exactly the derived rasters, catalogs and archived detector outputs
required for deterministic replay. The raw detector model is not included.
The following command requires a C++20 compiler, Make and standard Python
only; it verifies SHA-256 checksums, regenerates the camera frames and
compares the 24-case output and summary with the stored results.

```sh
make geographic-replay
make HOLDOUT=build/geographic-replay geographic-inspector
open build/geographic-replay/inspector.html  # macOS
```

The registration audit needs NumPy. If it is installed in a Python
environment, supply that Python command; the bundled reference tiles
and recorded observations allow fully offline replay:

```sh
make geographic-fresh-replay NUMPY_PYTHON=python3
```

This also replays the preceding alignment diagnostic and checks both nominal
and corrected case CSVs and paired outcome summaries. The original acquisition
and the full model-inference procedure can be repeated using the sibling
project's environment and cached checkpoint:

```sh
make geographic-acquire geographic-export
../lunar-crater-illumination/.venv/bin/python scripts/infer_frame_detections.py \
  build/geographic-holdout/frames --model-project ../lunar-crater-illumination \
  --expected-count 24
make geographic-evaluate
```

A new archive acquisition may encounter network or coverage failures. The
recorded fixture is authoritative for exact replay.

- [Acquisition provenance](../results/geographic-holdout/data-provenance.json) · [Initial failures](../results/geographic-holdout/initial-acquisition.json)
- [First nominal cases](../results/geographic-holdout/frame-cases.csv) · [Alignment audit](../results/geographic-alignment/alignment-audit.json) · [Corrected cases](../results/geographic-alignment/frame-cases.csv)
- [Fresh nominal cases](../results/geographic-fresh/nominal/frame-cases.csv) · [Fresh corrected cases](../results/geographic-fresh/aligned/frame-cases.csv) · [Paired fresh comparison](../results/geographic-fresh/paired-comparison.json)

## Limitations and next experiment

The map registration used a simple integer translation and nearby image
blocks, not a new geographically independent test or a full camera/surface
calibration. Catalog geometry was shifted into query-raster coordinates; a
flight system would need a consistent global coordinate model, uncertainty
in the alignment, and a calibrated physical camera. Camera poses were
synthetically rendered from real images, not captured on a descending
spacecraft. The sample is small, uses unequal physical pixel scales, and
reuses geographic areas and pose draws. The detector was not trained from
scratch or verified to generalize to unseen regions.

Before further probability or association changes, acquire a separate
geographic region with independently verified image-to-label registration.
Test the correction and the original negative-evidence hypothesis without
altering thresholds after evaluation. A stronger image-only matcher and
combined image/crater evidence are necessary comparators; do not interpret
improvements from better georeferencing as evidence that negative observations
alone improved navigation.
