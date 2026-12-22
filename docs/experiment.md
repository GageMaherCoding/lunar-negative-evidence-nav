# Milestone 0: controlled candidate-ranking experiment

The first test evaluates the probability model independently of camera pose
generation, landmark association, and ML inference.

## Data and controls

Each scene has four hypotheses with 12 disjoint observation slots. Four shared
crater slots intentionally create ambiguous geometry. The other slots independently
contain craters with probability 0.55. Visibility is a random unit-interval
proxy. A single true hypothesis is selected uniformly. All methods see the same
binary frame. Ground-truth visibility is not a measured illumination map.

For a true crater, the observation generator uses
`0.04 + exposure * (0.08 + 0.80 * visibility^1.3)`; for background it uses 0.04.
The scoring models instead use constant 0.45 or conditioned
`0.08 + 0.85 * visibility` for craters and 0.04 for background. Neither is fitted
to the observed frames. The model is intentionally misspecified in the stress
conditions: exposure 0.35 is unknown to the scorer; reversed visibility means
the scorer uses `1 - visibility` without changing the generator.
The scenarios replay the same seeded candidate scenes and random draws.
These choices make the nominal case informative about the mechanism, but bias
it toward visibility-based scoring by construction.

The four scoring methods form a 2-by-2 ablation: constant or conditioned
probabilities, positive-only or all observations. Independent Bernoulli slot
probabilities are summed in log space. Normalized score is calculated with
max-subtracted exponentials; these values are not necessarily calibrated
posterior probabilities, particularly for positive-only scores.

Unique top-1 accuracy includes no credit for ties; ties are reported separately.
Coverage is the fraction of trials with a unique winner and normalized score
at least 0.90. Incorrect accepted is the fraction of all trials where such a
winner was incorrect; divide by coverage for the conditional error among
accepted trials. Multiclass Brier score is summed over four hypotheses and
averaged across trials; smaller is better. No test threshold was optimized or
fitted. A proper future test must compare risk at matched coverage, not just a
common score threshold.

The simulator does not perform pose estimation or use meters, actual craters,
lunar lighting, sensor timing, a trained detector, or independent geographical
test cases. The initial result tests a synthetic mechanism, not performance on
the Moon. The next experiment must establish candidate projection and matching
on real geo-referenced repeat-pass imagery before assessing the research claim.

## Enforced engineering checks

- The C++ scorer is isolated from simulation and presentation.
- The probability type rejects NaN, infinity and out-of-domain values.
- Empty and incompatible observation sizes throw rather than silently truncate.
- Tests examine successful observations, absent observations, invalid inputs,
  complete/empty detections and underflow-safe scoring.
- Compiler warnings are errors; address and undefined behavior sanitizers
  instrument both the scoring tests and the whole initial experiment.
- `make check` is the acceptance gate. No formal verification is claimed.

This scope uses the engineering principles in Lauren Tan's
[All Code Is Slop (Except Mine)](https://www.youtube.com/watch?v=O_zcc6Xl12g):
start with boundaries and deterministic verification, and convert new defects
into tests before expanding the system.
