# Milestone 6: prospective hybrid and miss-consistency gates

Predeclared after the 64-case crater-pair pilot (which suggested a simple
fallback). Use a new pose seed 20270125, 16 poses per direction for each
of the four already inspected pairs, 128 distinct poses. The transformed
96x96 camera geometry and proposal/ranking algorithms are unchanged.
This is independent *pose draws*, not unseen geography or flight imagery.

For every pose compute the image-only unsigned gradient estimate once.
Evaluate three identical-pose detector conditions:
1. Nominal transformed full-tile detector circles.
2. Independently retain each nominal circle with probability 0.5.
3. The exact same retained circles plus three synthetic clutter circles,
   each with diameter uniform [6,18] camera pixels and center uniform in
   the full-circle visibility region (1 px margin).
A separate deterministic RNG uses seed 20270126, reset for each
pair/direction; never use pose ground truth for scoring. The camera
image is unchanged: this tests detector subsystem degradation, not
image corruption. Dropouts affect only detector circles, not the catalog.

Compare seven estimators on all 128 poses per condition:
- Image-only unsigned gradient.
- Geometry-first, fallback to image iff no scored crater candidate.
- Size+incidence positive-only first, same fallback.
- Size+incidence all first, same fallback.
- Latent reliability all first, same fallback.
- Conditioned positive-first with nominal missed-count veto.
- Conditioned positive-first with latent missed-count veto.

The last two test a different role for negative evidence: reject a
location as inconsistent when too few craters were matched, rather than
summing all misses into the ranking score. For the selected positive
candidate, use the exact independent Poisson-binomial lower-tail
probability P(X <= observed matched count) under its projected expected
circle probabilities p, fitted solely on Apollo data as before. The
nominal model uses the fitted p values. The latent model computes
the distribution for each shared reliability mode (p multiplied by
factor), then takes the prior-mass-weighted mixture of tail probabilities.
If the relevant tail is strictly below .05, use the image-only result.
Otherwise use the selected crater candidate. No tuning, additional gate,
ground-truth association, score calibration or tie-handling changes.
The tail is a heuristic consistency statistic, not a calibrated p-value:
the candidate was selected using the same observations; detection errors
are correlated and catalog completeness is unknown.

Primary outcome: joint-success count at the existing thresholds. Report
all cases and per-pair results, crater candidate availability, oracle
candidate recall, count of fallback/veto switches, false vetoes
(correct crater replaced by wrong image) versus helpful vetoes
(incorrect crater replaced by correct image), and latency. An estimator
that always returns an image should not be described as safe to fly.
Success criterion for the simple hybrid: geometry-first beats image-only
by >=10 correct poses in nominal condition, loses no more than 5 correct
poses relative to image-only in either stress condition. Success criterion
for negative-evidence consistency over positive-first: a veto variant
improves total joint successes across stress modes by >=5, with <=2 losses
in nominal. Both tests are development evidence only.
