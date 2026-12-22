# Milestone 9: fit detectability on actual frame detections

Predeclared after the detector-input ablation. The model trained on
full lunar map tiles is a distribution mismatch when used for actual
96px rendered camera-frame detector output. Use the fixed resized
adapter to isolate recalibration, not because it is a validated adapter.

Training: actual frame observations from seed 20270127, Apollo development
pairs only. Deduplicate identical image/pass/trial observations (20
distinct training frames). Use the known benchmark pose only for training
labels: project complete catalog circles into the frame, apply the same
size/center gates and greedy one-to-one associations as pose scoring,
record matched/unmatched expected circles. Fit constant, size-only,
size+incidence logistic models using existing code and regularization.
Use original catalog diameter in map units as before; fit clutter
density (unmatched observations + 0.5) / total camera area expressed in
map pixels (96^2 * true scale^2). This preserves the candidate scoring
formulas instead of changing features or association thresholds.

Prospective evaluation: generate 32 new camera poses, seed 20270129,
four per pair/direction; run the actual cached model at fixed resize
adapter, threshold and input contrast. For calibration statistics,
deduplicate identical tile/pass/trial across Apollo pairs; keep King as
separate transfer site (not independent geography because already seen
in previous experiments). Evaluate Brier and log loss on expected circles
at truth, comparing whole-tile-trained and frame-trained constant,
size and size+incidence models. Catalog completeness and association
error remain important limitations, and circles in overlapping frames
are not independent samples.

For pose ranking, compare old and new calibration with identical crater
proposals and associations, positive, all-observation, latent and
nominal-veto hybrid policies (same image-only fallback); image-only is
unchanged. Both use the same actual detector circles. Record every
pose, oracle candidate recall, calibration coefficients, clutter,
and success. Desired outcome: frame-trained conditioned Brier improves
on held-out Apollo frames AND King; full conditioned negative score
improves over its own positive-only control by >=2 joint successes
out of 32 without losing more than one King success. No tuning after
results. Camera frames are synthetic warps of real images and the
test uses already inspected geography, so this is a pilot transfer
study, not a calibrated flight system.

## Posthoc diagnostic (added after primary results)

The frozen calibration results improve Brier scores but worsen full
pose ranking. As a diagnostic only, swap the old/new learned p models
and the old/new clutter densities independently. This 2x2 comparison
uses the same evaluated test frames and unchanged ranking; it is not
a new validation set and does not select production parameters.
