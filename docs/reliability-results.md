# Milestone 3: shared-frame reliability

The C++ likelihood marginalizes over a single latent detection reliability
for the entire observation rather than penalizing missing landmarks using
only fixed per-crater probabilities. See the predeclared
[protocol](reliability-protocol.md). The mixture is implemented in
`src/reliability.cpp`, independent of data and experiment state.
Log-sum-exp preserves numeric stability; the posterior mean reliability
is available for diagnostics.

## Independent synthetic stress benchmark

20,000 generated scenes per condition, seed 20270107, four candidate locations
and 12 observation slots. Results are unique-correct rankings (ties unresolved)
and Brier scores. This is an independent synthetic seed, not new lunar data.

| Condition | Fixed conditioned accuracy | Latent accuracy | Fixed Brier | Latent Brier |
|---|---:|---:|---:|---:|
| Nominal | 78.835% | 78.510% | 0.29828 | 0.30593 |
| Degraded | 44.645% | 46.770% | 0.75486 | 0.64778 |
| Mixed exposure | 56.675% | 58.010% | 0.59326 | 0.53212 |
| Reversed visibility | 42.010% | 42.890% | 0.82527 | 0.74606 |
| Local corruption | 47.755% | 49.335% | 0.71351 | 0.64201 |

For mixed exposure, at matched 50% availability, fixed conditioned scoring
had 2,869 incorrect or unresolved rankings in 10,000 accepted cases; latent
scoring had 2,549. Relative reduction: 11.15%, short of the predeclared 20%
target. Nominal accuracy decreased 0.325 percentage points, below the
five-point tolerance. The Brier improvement in mixed exposure is approximately
10.3% relative. At a raw 90% score threshold, wrong accepted cases decreased
from 795 to 189, but coverage also decreased from 4,769 to 2,597 of 20,000;
that threshold comparison cannot by itself establish safer operation.
The 50%-availability comparison is the relevant comparator.

Under reversed visibility, the mixture remains worse than the simpler
constant all-observation model (62.395% accuracy). It cannot fix an incorrect
physical visibility model. With local corruption, an oracle given the true
per-slot exposure does better (53.545%); a global latent variable only
partially models spatially heterogeneous degradation. Neither oracle is a
deployable model. See [all methods and stress cases](../results/reliability.csv).
The model and prior have not been estimated from an actual lunar sensor.

## Real imagery diagnostic replay

The frozen repeat-pair data, catalog, fitted coefficients and associations
are unchanged. Marginalization is applied to the same candidate evidence
and combined with the original fused visual rank prior. All original
rankings, calibration predictions and coefficients reproduce byte-for-byte.

| Method | Apollo opposite tile 22 | Apollo same direction | Apollo opposite tile 59 | King |
|---|---:|---:|---:|---:|
| Fixed conditioned all observations | 29/32 | 29/32 | 18/32 | 32/32 |
| Latent reliability all observations | 30/32 | 31/32 | 18/32 | 32/32 |
| Conditioned positive only | 29/32 | 31/32 | 18/32 | 32/32 |
| Strongest individual visual comparator (descriptive per-pair) | 30/32 | 32/32 | 30/32 | 32/32 |

The latent model recovers three windows relative to fixed all-observations
scoring across the Apollo data but does not establish improvement over the
strongest visual method. It ties the 32/32 transfer ceiling. All imagery
was inspected during earlier work and this replay is a post-hoc diagnostic.
Posterior mean reliability is a candidate-dependent explanatory quantity,
not a measured camera exposure. See [case-level replay](../results/latent-replay.csv).

## Verification and reproduction

```sh
make check
make repeat-check repeat-reproduce repeat-sanitize
make inspector
```

The local checks include strict compiler diagnostics, deterministic unit
tests validating a two-slot joint mixture, address and undefined-behavior
sanitizers, byte-for-byte replay of original synthetic scores and repeat
rankings, and auditing the final candidate list. Cross-platform floating
point library differences may cause last-digit differences; the verified
byte comparison is on this machine.

The next scientific step is to build a more realistic camera pose benchmark
and acquire genuinely new geographically held-out images. The current
negative-evidence approach is a promising but not yet empirically validated
navigation method.
