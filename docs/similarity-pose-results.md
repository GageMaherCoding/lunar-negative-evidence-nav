# Four-parameter pose results

Protocol: [frozen specification](similarity-pose-protocol.md). Results use 64
deterministic queries from four repeat-pass LROC tiles. A query is reprojected
with a synthetic planar transformation, not captured by a real descent
camera. The four methods share the same coarse-to-fine search except the
translation-only capacity control. No parameters were changed after the
repeat-pass run.

## Success counts

Joint success means at most 4 map pixels center error, 7.5 degrees roll
error and 12.5% relative scale error, all simultaneously.

| Tile / pair | Intensity NCC | Gradient magnitude NCC | Unsigned gradient | Translation only |
|---|---:|---:|---:|---:|
| Apollo 22, opposite sun | 0/16 | 0/16 | 0/16 | 0/16 |
| Apollo 22, similar sun | 11/16 | 7/16 | 13/16 | 0/16 |
| Apollo 59, opposite sun | 1/16 | 5/16 | 1/16 | 0/16 |
| King, transfer site | 14/16 | 5/16 | 13/16 | 1/16 |
| All | 26/64 | 17/64 | 27/64 | 1/64 |

Across all queries unsigned gradient achieved median center error 4.83 pixels
(4.35 m on the nominal raster), versus 29.18 pixels for intensity NCC,
52.43 for gradient magnitude and 82.69 for translation only. Its center
success count is 30/64, compared with 27, 22 and 5 respectively. A center
success is not necessarily a joint pose success. The 64 cases reuse a
small number of overlapping map areas and are not independent geographic
samples. King was already inspected before this benchmark.

A representative optimized local run took approximately 12 ms median for
the complete shared four-method search per query, not for each individual
metric. Timing is not included in versioned deterministic outputs and
should not be treated as a flight hardware latency estimate.

## Diagnostic after the frozen experiment

Run the identical pose sequence and method against the *same* pass used to
render each query. This diagnostic was proposed after observing the main
results; it is not a second held-out benchmark or a tuned algorithm.

| Tile / pair | Intensity NCC | Gradient magnitude NCC | Unsigned gradient | Translation only |
|---|---:|---:|---:|---:|
| Apollo 22, opposite-sun source images separately | 13/16 | 7/16 | 9/16 | 0/16 |
| Apollo 22, similar-sun source images separately | 14/16 | 8/16 | 11/16 | 1/16 |
| Apollo 59 source images separately | 13/16 | 8/16 | 7/16 | 1/16 |
| King source images separately | 16/16 | 9/16 | 13/16 | 0/16 |
| All | 56/64 | 32/64 | 40/64 | 2/64 |

The large drop from same-pass to opposite-sun on Apollo 22 supports
illumination change as a major difficulty. The same-pass misses also show
that the fixed coarse search and metric are imperfect even without a
pass change; this diagnostic cannot separate aliasing, sampling and
local minima. An off-grid, contrast-inverted high-frequency synthetic
unit-test texture also exposed a wrong basin during development; the
polarity-invariance test therefore separately checks a represented coarse
pose rather than asserting global convergence.

The best method is not consistent across pairs. The translation-only
control is structurally unable to represent unknown rotation and scale;
the other three methods are the meaningful matched-capacity comparisons.
Nothing here tests whether negative evidence rescues a pose: landmark
projection under similarity transforms and calibrated uncertainty remain
future work. Planar scale is an altitude proxy, not an altitude estimate.

## Reproduce and audit

```sh
make pose-check
make pose-reproduce
make pose-data-sanitize
```

The validator checks every expected case/method, identical ground truth
across pairs and directions, error arithmetic, footprint bounds and
thresholds. The reproducibility target repeats both runs and compares
all non-timing CSV fields and derived summaries byte for byte on the
same machine. Versioned results:
[repeat-pass cases](../results/pose-cases.csv),
[same-pass cases](../results/pose-same-pass.csv),
[summary](../results/pose-summary.json).
