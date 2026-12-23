# Does filtering damaged camera images work in a new region?

We applied the previously defined visibility-aware navigation method to
16 generated camera views of two March 17 Impact tiles, which were not used
to develop the navigation method. The existing crater detector may have seen
these tiles in its upstream training dataset. The entire navigation method,
camera poses, noise, obstruction and comparison rules were fixed before
measuring the new-region robustness results.

Each camera pose has three versions of the same image: undamaged, noisy,
and with the middle third replaced by zeros. Every method navigates the same
quantized image for that pose and condition. The adapted detector fills
digitally blank columns neutrally and computes contrast on visible terrain
only; the navigation method skips invisible crater outlines and filters
misleading brightness edges.

## Results

| Navigation method | Original image | Noise | Middle third blocked |
| --- | ---: | ---: | ---: |
| Ordinary image matching | 8/16 | 3/16 | 0/16 |
| Ordinary image + detected craters | 13/16 | 4/16 | 2/16 |
| Visibility-aware image matching | 7/16 | 6/16 | 6/16 |
| Visibility-aware fusion, unchanged detector | 12/16 | 9/16 | 7/16 |
| Visibility-aware fusion, adapted detector | **13/16** | **10/16** | **10/16** |

The adapted version meets the frozen robustness criterion: it improves
both damaged-camera conditions without lowering the number of successes
on original images. One clean estimate improved and another worsened;
equal total counts do not mean identical estimates. In noise it gained
seven successes and lost one relative to ordinary fusion. In obstruction
it gained eight successes and lost none. The unchanged-detector version
does not meet the full criterion because it lost one clean success.

Missing-crater evidence did not surpass the detected-only fused method.

| Pipeline | Detected only (original / noise / blocked) | Detected + missing |
| --- | --- | --- |
| Ordinary | 13 / 4 / 2 | 12 / 2 / 2 |
| Visibility-aware, ordinary detector | 12 / 9 / 7 | 12 / 9 / 7 |
| Visibility-aware, adapted detector | 13 / 10 / 10 | 12 / 10 / 10 |

All cells are counts out of 16. Shared camera-reliability scoring also did
not improve on detected-only fusion. These 16 views are reused across
conditions and methods, not independent samples of different spacecraft
trajectories. The result supports improved handling of a particular kind of
camera damage on a new navigation region, not the original hypothesis
that missing craters improve pose ranking.

## Reproduce and inspect

```sh
make second-visibility-replay
make second-visibility-sanitize
make visibility-inspector
open build/visibility-inspector.html  # macOS
```

The offline replay regenerates the camera rasters, verifies the detector
input hashes, uses recorded detector circles, and compares results with
the archived cases and summary. The sanitizer checks all nine pipeline and
condition combinations for undefined operations and invalid memory access.
Both passed on the development Mac; all 1,008 case rows reproduced exactly.
The inspector combines these and the earlier 1,512 Highland/Reiner rows,
and lets readers inspect the actual camera rasters and measured estimates.

[Data acquisition and alignment](second-geographic-holdout-results.md) ·
[Frozen protocol](visibility-aware-fusion-protocol.md#frozen-geographic-transfer-extension) ·
[Detailed results](../results/second-geographic-visibility/visibility-summary.json) ·
[Recorded cases](../results/second-geographic-visibility/)

The earlier [visibility study](visibility-aware-fusion-results.md) describes
the mask and its limitations. In both studies the black column rule handles
a digital obstruction, not general shadows or arbitrary camera obstacles.
