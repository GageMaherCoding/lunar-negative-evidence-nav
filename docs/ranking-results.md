# Milestone 2: learned detectability and negative evidence

A C++20 logistic calibration and landmark likelihood ranker were evaluated
on the predeclared repeat-pair protocol. The detector itself is the existing
NASA–IBM model; no new deep neural detector was trained. The new learned
component is a small, L2-regularized probabilistic detection reliability model.
Its use in the landmark scorer is a research prototype.

## Calibration

Fit only on five unique Apollo tile/pass observations: 456 crater labels.
The repeated Apollo 22 A pass is counted once (first pair in the manifest).
The two King passes provide 412 label observations from a separate site,
not an independent sample of 412 physical craters. The likelihood evaluates
all observations, including missing detections. Duplicate capture frames are
not counted twice. Unmatched development detections (66) estimate a uniform
clutter intensity with a 0.5 pseudo-count: 0.00020294 per pixel squared.

| Detection model | Apollo Brier (fit) | King Brier (transfer) | King negative log likelihood |
|---|---:|---:|---:|
| Constant | 0.24444 | 0.23529 | 0.66355 |
| Size | 0.20271 | 0.18112 | 0.56245 |
| Size + local incidence | 0.18784 | 0.17440 | 0.54479 |

Adding local incidence to diameter modestly improves probability calibration
on this separate-site pilot (3.7% relative Brier reduction versus size alone).
The fitted incidence cosine coefficient is negative (-2.8136), indicating
higher detector reliability at more oblique solar incidence in these data,
conditional on size. This is not evidence that deeper shadow always improves
detection: the observed range, detector preprocessing and catalog are limited.
The model uses query-pass map incidence from archive geometry; no DEM ray-
tracing is implemented. King was already examined in the previous detector
study, and its site appeared in upstream model training elsewhere.

## Localization

Unique cases within 4 nominal map pixels (3.6 m), 32 per pair. The visual
rank-fusion baseline is intentionally preserved; each ranker gets the same
shortlist.

| Method | Apollo opposite tile 22 | Apollo same direction | Apollo opposite tile 59 | King transfer |
|---|---:|---:|---:|---:|
| Strongest individual geometry baseline (per-pair, descriptive) | 30 | 32 | 30 | 32 |
| Pixel rank fusion | 13 | 32 | 19 | 32 |
| Constant, positive-only | 29 | 30 | 18 | 32 |
| Constant, all observations | 28 | 29 | 18 | 31 |
| Size, positive-only | 29 | 30 | 18 | 32 |
| Size, all observations | 29 | 29 | 18 | 31 |
| Size+incidence, positive-only | 29 | 31 | 18 | 32 |
| Size+incidence, all observations | 29 | 29 | 18 | 32 |
| Reversed incidence, all observations | 18 | 18 | 16 | 24 |

The principal research hypothesis is **not supported by this pilot**:
the conditioned all-observation model did not improve over its positive-only
ablation. Size+incidence improved calibration, and landmark evidence rescues
many incorrect fused rankings on opposite-sun tile 22, but harms or ties
stronger baselines elsewhere. No improvement can be observed on the 32/32
King ceiling. The reversed-incidence stress model substantially damages
accuracy (24/32 vs 32/32 on King). A confident visibility model can be
dangerous when incorrect.

In the 96 development cases, conditioned positive-only has 18 misses/errors
at full availability; conditioned all-observations has 20. At 75% availability
(based on method-specific winner/runner-up gap), both have 7/72 errors.
On King both have 0/32 full-availability errors; size-only all-observations
has 1/32. These are descriptive matched-coverage subsets, not calibrated
mission acceptance thresholds. See [summary](../results/ranking-summary.json)
for risk-coverage, smaller/larger pose tolerance sensitivity, probability
calibration bins and all model coefficients.

## What to investigate next

1. Negative evidence is intrinsically sensitive to errors in the predicted
   per-landmark reliability. Model *shared frame reliability* as a latent
   variable and marginalize across it, rather than treating every miss as
   an independent, fully trusted failure.
2. Preserve geometry as a strong control; compare uncertainty-aware use
   of misses under geometric ambiguity, instead of merging unreliable visual
   rankers into the prior.
3. Add independent, more challenging geographic imagery and actual 3D
   camera projection; real queries must be re-inferred in each camera frame,
   rather than cropped from full-tile predictions.
4. Predeclare a new evaluation split before tuning any further on new
   captures. Existing Apollo and King data are now development/diagnostic
   evidence for subsequent algorithm changes.

The tested implementation is real map-registered imagery retrieval with
translation-only candidates and simplified greedy assignment. It is not
full camera pose estimation, not flight-validated and not a demonstration of
a new state-of-the-art algorithm.

## Reproduce and verify

```sh
make check
make repeat-check
```

The latter uses the exported local data and cross-checks source hashes, all
128 cases, each ranking against its actual retrieved shortlist and the unique
development calibration population. [Case rankings](../results/rankings.csv),
[calibration samples](../results/calibration.csv), and
[model coefficients](../results/models.csv) are retained.
