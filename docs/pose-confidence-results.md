# Can missing craters tell us when not to trust a pose?

Instead of changing the camera estimate, this experiment kept the estimate
from image-gated, detected-crater navigation fixed. We then compared six
ways to rank the estimates by confidence, and accepted the same fraction
of estimates in each study, camera condition, and processing pipeline.

## Main result

For the adapted detector, accepting 75% means accepting 90 of the 120
estimates (the same 40 underlying generated poses, under three damage
conditions). Lower counts of incorrect accepted estimates are better.

| Ranking signal | Clean (30 accepted) | Noise (30 accepted) | Blocked (30 accepted) | Total (90 accepted) |
| --- | ---: | ---: | ---: | ---: |
| Image matching score | 1 | 5 | 5 | 11 |
| Number of matched craters | 0 | 4 | 3 | 7 |
| Detected-crater score | 0 | 4 | 3 | 7 |
| Detected + missing score | 0 | 5 | 4 | 9 |
| Shared-reliability score | 0 | 4 | 3 | 7 |
| Missing-crater penalty alone | 5 | 12 | 8 | 25 |

The primary comparison did not support including missing evidence: nine
incorrect estimates were accepted instead of seven, at identical
availability. Accepting half the estimates produced one incorrect
acceptance for both detected-only and detected-plus-missing; the
shared-reliability score had zero, but this is an exploratory observation
on a small sample, not an independently validated threshold.

| Processing pipeline | Detected only, 75% | Detected + missing, 75% |
| --- | ---: | ---: |
| Ordinary | 37 wrong / 90 accepted | 39 wrong / 90 accepted |
| Visibility-aware, ordinary detector | 16 / 90 | 22 / 90 |
| Visibility-aware, adapted detector | 7 / 90 | 9 / 90 |

These rankings use no known pose while choosing estimates; the known
generated pose is only used to evaluate the decision. Because the threshold
depends on the scores of the entire batch, this is not a confidence
threshold that can be applied to a single new camera image. Additionally,
the aggregate counts reuse the same 40 underlying views and are not
independent trials. The results are retrospective, rather than a fresh
generalization experiment.

```sh
make pose-confidence-replay
```

[Fixed comparison protocol](pose-confidence-protocol.md) ·
[All per-region and per-condition counts](../results/pose-confidence/confidence-summary.json)

The missing-only term is particularly weak: a false pose with no expected
craters can carry little or no missing penalty. Negative evidence needs a
model of visibility, expected landmark density, and reliable associations;
raw penalties alone are not an adequate confidence measure.
