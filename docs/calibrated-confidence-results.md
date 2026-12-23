# Can an individual estimate be accepted or refused?

The earlier confidence experiment needed to compare an entire batch
before deciding which estimates to accept. Here we fitted a small
logistic model: it combines scores and crater counts to estimate the
probability that one selected camera pose is correct. It does not
change the selected camera location or see its true location when
making the decision.

The models were trained on 72 cases from the earlier Highland/Reiner
visibility study (24 underlying generated poses, each in three image
conditions). The model with positive evidence uses image similarity,
detected-crater score, number of matched craters, and retained detection
count. The second model also includes the expected visible crater count
and missing-crater score.

## Transfer results

Brier score is the mean squared difference between predicted probability
and actual correctness (0 or 1). Lower scores are better. The cutoff is
fixed at an estimated 0.8 probability; it is not adjusted based on each
test batch.

| Test set / model | Brier score | Correct accepted | Wrong accepted | Correct refused | Wrong refused |
| --- | ---: | ---: | ---: | ---: | ---: |
| March blank-column stress, base | **0.0778** | 29 | **0** | 4 | 15 |
| March blank-column stress, with missing evidence | 0.2263 | 33 | 10 | 0 | 5 |
| Fresh spatial-mask views, base | **0.0891** | 65 | **0** | 18 | 37 |
| Fresh spatial-mask views, with missing evidence | 0.1442 | 66 | 10 | 17 | 27 |

Across the 168 test estimates, the base model accepted 94 correct
estimates and no wrong estimates, while refusing 22 correct and 52 wrong
estimates. This is a descriptive result across repeated conditions on
56 underlying camera poses. It does not establish zero risk or
independently calibrated probabilities. The absence-augmented model
accepted just five additional correct estimates but twenty wrong ones.
The prespecified criterion for additional missing evidence failed.

On training data, adding absence features slightly improved Brier score
(0.0626 to 0.0599) but that improvement did not transfer. The learned
missing-term weight was negative: conditional on the other features,
larger missing penalties increased the fitted confidence estimate. The
small, correlated training set may have learned a local terrain-density
relationship rather than generalizable reliability. That interpretation
is a hypothesis, not a causal finding.

One illustrative held-out failure is March tile 370, pass A, trial 1
(original image in the spatial study). The chosen position was about
136 meters off on the planar map. The base model refused the estimate
(39.5% predicted confidence), while the absence-augmented model accepted
it (98.5%). This is a single example, not a separate evaluation.

## Reproduce the models and decisions

The fitting script uses standard-library Python. Its frozen coefficients
are exported into a small text file. The navigation engine implements
the same logistic prediction as a pure C++ function in
`src/confidence.cpp`; it can optionally produce a sidecar confidence file
alongside a normal fused pose evaluation using `--confidence-models`.
The confidence calculation does not modify the navigation pose.

```sh
make calibrated-confidence-replay NUMPY_PYTHON=python3
make calibrated-confidence-sanitize NUMPY_PYTHON=python3
```

The replay verifies the fitted model, regenerates the camera-frame
experiments, compares all original selected poses to archived outputs,
and checks the C++ predictions against the Python model to within
2e-9. Memory-safety checks include the confidence prediction and the
navigation benchmark. No neural-network download is needed.

The full offline replay and all twelve sanitizer evaluations passed
on the development Mac. Both runs verified 480 individual confidence
predictions against Python and reproduced all original pose results.
The standard GitHub Actions verification also passed. The visual
inspector displays both confidence estimates for the adapted,
detected-only selected pose, labeled by training versus held-out
partition.

[Frozen protocol](calibrated-confidence-protocol.md) ·
[All model metrics and coefficients](../results/calibrated-confidence/calibrated-confidence-summary.json) ·
[Exported coefficients](../results/calibrated-confidence/confidence-models.tsv)

## What this does and does not establish

A fixed single-frame decision rule is a more practical experiment than
selecting a percentage of a retrospective batch. However, the
Highland/Reiner training data is small, the spatial experiment uses
previously inspected sites, the recorded test sets were not collected
blindly, and their underlying imagery may have been used to train the
crater detector. The cutoff is a model output threshold, not a verified
80% safety guarantee. A prospective test with independent regions,
realistic camera damage, and motion sequences is needed before using
it as an operational decision rule.
