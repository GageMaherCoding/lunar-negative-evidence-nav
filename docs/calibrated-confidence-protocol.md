# A fixed confidence estimate for an individual camera pose

The earlier confidence comparison ranked an entire batch. It could not
decide whether to accept a single image estimate without knowing the
other scores. We now test a regularized logistic model (a model that
maps a weighted sum of observed features into a probability of a
correct estimate). This is a retrospective transfer analysis with
frozen training and test partitions, not a prospective flight safety
validation.

## Fixed input and data partitions

Use only the already selected `gated_positive` pose for each case; this
model never changes the chosen camera location or uses known pose as
input. The target is the recorded joint-correctness flag.

Train solely on the 72 rows of the adapted Highland/Reiner
[blank-column visibility study](visibility-aware-fusion-results.md)
(24 generated poses under three conditions, seed 20270208). Do not
train on March, or the later spatial-mask study.

Test without tuning on two sets:

- 48 adapted March rows from the identical blank-column visibility
  protocol (16 poses under three conditions, seed 20270207).
- 120 spatially adapted rows (40 different poses under three conditions,
  seed 20270209). Report Highland/Reiner and March separately as well
  as the pooled descriptive results.

We have already examined overall navigation performance and simple
ranking results on these studies; neither test set is blind or an
independent detector-training holdout. We have not fitted or examined
these confidence models' outputs.

## Fixed models

Base features: image similarity at the selected pose, detected-only
score, number of matched craters, and total retained detection count.

Absence-augmented features: all four base features plus expected visible
crater count and the missing-crater term (detected + missing score minus
detected-only score). The extra features test whether expectations and
missing detections improve confidence *conditional on the positive
evidence*.

Compute each feature's mean and population standard deviation using
training data only; use scale one for a constant feature. Fit an intercept
and standardized feature weights by minimizing average binary
cross-entropy plus 0.05/2 times the sum of squared slope coefficients
(no penalty on intercept). Start with all weights zero. Full-batch
gradient descent step size is 1 / ((feature count + 1)/4 + 0.05), a
conservative bound for these standardized features. Stop when the maximum
absolute gradient is below 1e-8, or fail if 10,000 steps do not converge.
No hyperparameter or threshold changes after seeing held-out results.

Report Brier score (mean squared error of estimated probability versus
actual success), mean cross-entropy, and counts of accepted correct,
accepted incorrect, refused correct and refused incorrect at fixed
probability thresholds 0.5, 0.8 and 0.9. Do not re-estimate the thresholds
from the test batch. Report the same metrics for training as a
diagnostic, not as evidence of generalization.

Primary criterion: the absence-augmented model should have a strictly
lower Brier score on both the March blank-column and fresh spatial
sets than the base model, and at the 0.8 threshold accept no more wrong
estimates and at least as many correct estimates on each entire test set.
Report all outcomes even if the criterion fails. The sample is too small
and correlated to claim calibrated reliability for a real spacecraft.
