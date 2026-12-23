# Geographic holdout: frozen first test

## Question
Do the existing image and crater navigation methods transfer to regions
not used to design, fit, or inspect the navigation system? Does using
missing craters improve navigation over only using detected craters?

## Selection (fixed before downloading new image pixels or running navigation)
Use the official SomBench test-label split, pinned to revision
`79419eb3486b2dd9ad09a283802e0bb8d75c767d`. The labels are expert crater
annotations on the published Lunar Reconnaissance Orbiter Camera chips.
Exclude Apollo 17 and King Ejecta, already inspected in our navigation work.
Select the first and last (nonoverlapping corners) standard test tiles of
Highland Photom's box 3, the only standard test tile at March 17 Impact,
and the first standard test tile at Reiner Gamma. Apollo 15 has only a large
test tile, excluded from this standard-chip protocol.

| Name | Region | Tile ID | Pass A | Pass B | Nominal m/pixel |
| --- | --- | ---: | --- | --- | ---: |
| holdout_highland_199 | Highland Photom | 199 | M1250914712R | M1137928176L | 1.1 |
| holdout_highland_214 | Highland Photom | 214 | M1250914712R | M1137928176L | 1.1 |
| holdout_march_369 | March 17 Impact | 369 | M120012567R | M1259101030R | 4.0234375 |
| holdout_reiner_401 | Reiner Gamma | 401 | M1145177302R | M1167561301R | 2.7 |

Passes selected using archive-wide metadata only: opposite sunlight,
similar magnitude of incidence, relatively low emission, phase approximately
15–65 degrees. If a pass cannot cover the tile or metadata/inputs cannot
be verified, record the failure; do not replace it after seeing navigation
results. Source imagery and labels may be familiar to the upstream pretrained
detector, which was trained on other boxes at the sites. Geographic holdout
here applies to the navigation development and calibration, not to the
detector's training population.

## Preparation
Use the sibling project's existing PDS layout verification and range reader.
Check that the published label grid correlates with its exact source raster
(Pearson r >= 0.95). All images must have full finite archive coverage.
Resample each pass by integration samples centered on each label-grid pixel:
cell width max(1.2 m, label spacing), number per axis ceil(cell/native pixel
spacing), then average. This means the larger March and Reiner pixels are
coarser than Highland; report center errors in both pixels and meters and
do not conflate the sites. Use the original landmark-alignment procedure
to audit potential translation to the labeled chip; retain nominal archive
projection unless its existing quality criteria pass, then apply that
translation using fresh samples. No image scores or navigation results
determine the alignment. Record coverage, alignment and bytes/hashes for
reproduction. Use the same complete, nontruncated, >=5-pixel crater catalog
and unchanged confidence threshold 0.662857. Contrast-only full-tile
detector input maps the 10th/90th percentile I/F to DN 46/75, as does the
existing camera-frame adapter. The detector weights remain fixed.

## Evaluation
Train the existing constant, size-only, and size+incidence probabilities and
clutter on the exact five previously used development passes (456 samples).
No new holdout labels or detections enter fitting or threshold selection.
Run the existing four-parameter 96-pixel camera renderer and pose estimator,
with fresh seed 20270203 and four poses in each pass direction per tile.
The same poses/RNG across tiles help paired comparison; they are not
independent geographic replicates. Use actual detector inference on rendered
frames; archived whole-tile detections transformed into views are a separate
control, not the primary result. Compare the frozen image-only, geometry
fallback, detected-crater-only, all-observation, nominal count veto, latent
count veto methods. Joint success requires <=4 map pixels center error,
<=7.5 degrees roll, <=12.5% relative scale error, all simultaneously.
Report counts per tile and across sites; include candidate recall, fallback,
per-case center error in meters, and matched improvements/regressions versus
the positive-only method and image-only. Primary criterion: missing-evidence
method must improve actual-frame joint success over positive-only without
losing to image-only; otherwise explicitly report failure. No model selection
on these holdout results. A future improved method must use new data or
clearly label reanalysis of the same holdout as exploratory.

These are synthetic camera poses generated from independently captured real
orbital images, with approximate georeferencing and a flat-map camera model.
They are not real spacecraft descent imagery or a flight safety assessment.
