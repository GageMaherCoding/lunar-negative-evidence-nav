# Milestone 3: marginalizing shared detector reliability

Predeclared after viewing Milestones 0–2, before running this new experiment.
Existing Apollo and King imagery are now development diagnostics only. The
new evaluation is an independent synthetic seed and changed sensor conditions,
not geographical or flight validation.

## Research motivation

The original model assumes independent detection failures and fixed detector
probabilities. A single dark, blurred or degraded frame can reduce detection
probability for every landmark. When likelihood scores treat each missing
observation as fully reliable, multiplying many missed probabilities can
produce overconfident incorrect position estimates.

Introduce a common latent reliability factor r in (0,1] for the entire frame.
For each projected landmark, transform nominal detectability p into
q + r(p-q), where q is the background false alarm probability. In the
real landmark likelihood (which already models uniform clutter separately),
transform p to r*p. Evaluate the conditional score for several r values and
marginalize using log-sum-exp with a fixed prior.

Prior modes (r, mass): (0.20, 0.15), (0.50, 0.20), (0.80, 0.25), (1.00, 0.40).
These are deliberately coarse uncalibrated modes, chosen before evaluation,
not fitted on the test generator. This can model correlations induced by
frame degradation but cannot correct reversed/invalid visibility or local
occlusion models. Hypothesis: at matched availability, marginalizing r reduces
the risk associated with degraded observations while retaining most nominal
performance. Proposed success criterion: at least 20% relative reduction in
wrong accepted predictions at 50% availability in mixed exposure, with no
more than five percentage points nominal accuracy loss versus fixed all-
observations scoring. Failure is informative.

## Synthetic evaluation

Reuse the original 4-candidate/12-slot scene construction and differ from
the scoring model's detection curve. Seed 20270107, 20,000 independent generated
scenes per scenario; identical candidate scenes and random draws across scenario
conditions. Each scene draws an auxiliary unit random before observation
simulation, regardless of scenario.

- Fixed nominal exposure 1.
- Degraded exposure 0.35.
- Mixed exposure uniformly [0.15, 1]; a shared frame-wide latent variable.
- Reversed visibility model, nominal exposure.
- Local corruption: nominal exposure left half of slots, 0.20 on right half,
  not described by the global latent model.

Compare constant all, nominal conditioned positive-only, nominal conditioned
all, marginalized conditioned all, and an exposure-informed oracle
conditioned all (uses true global exposure, unavailable at runtime; for
local corruption uses true per-slot exposure). Oracle still uses misspecified
scoring curve. Keep all outputs including model failures. Confidence is
normalized score across 4 candidate hypotheses, not a calibrated probability
for positive-only scores. At ties count unresolved and don't count as correct.
Report unique top-1 success, multiclass Brier, wrong accepted at 90% score
threshold, and incorrect rankings among the top 25%, 50%, 75%, 100% by
confidence. Ties count as errors if included in the matched-availability
ranking. No outcome-based tuning.

## Real data replay

If the synthetic test passes implementation checks, retain the existing
frozen geometric shortlist, associations, map catalog and calibration on
previously examined Apollo/King data. Add marginal reliability as an
exploratory ranker using shared r integration over the same likelihood
terms. Compare to fixed and positive-only using the same visual prior.
This is a mechanism diagnostic only; no claim of new independent validation.
