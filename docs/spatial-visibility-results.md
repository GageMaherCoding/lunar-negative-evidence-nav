# Navigation with missing patches of camera input

The previous camera-mask experiment recognized entire missing columns.
An obstruction that covers only part of a column still caused the
navigation system to use misleading image edges and expect invisible
craters. The spatial mask extends the earlier approach to any exactly
black digital rectangle at least eight pixels wide and eight pixels tall.
It does not learn the actual corruption location.

We generated 40 new camera poses over five previously examined lunar
tiles: 24 in Highland/Reiner and 16 in March 17 Impact. Each pose uses
the same underlying real orbital photograph in three versions: original,
one interior obstruction, and two separate obstructions plus noise.
The detector was run directly on all altered images, using the existing
column-adapted image preparation and the new spatially adapted preparation
(240 detector inputs in all).

## Main measured results

Correct camera pose requires position error ≤4 map pixels, rotation error
≤7.5 degrees, and relative scale error ≤12.5%.

| Detected-only image/crater fusion | Original | Interior obstruction | Two obstructions + noise |
| --- | ---: | ---: | ---: |
| Previous column mask + detector | 37/40 | 3/40 | 2/40 |
| Spatial mask, same detector | 37/40 | 23/40 | 13/40 |
| Spatial mask, spatially adapted detector | **37/40** | **30/40** | **16/40** |

The spatially adapted method gained 27 correct estimates and lost none
with the interior obstruction relative to the previous method. It gained
14 and lost none with two obstructions plus noise. The mask on its own,
without changing detector outputs, also met the prespecified criterion.
All clean estimates were unchanged in correctness. This shows that a
more spatially precise mask accounts for a large portion of the improvement;
adapting the detector adds further gains.

| Region | Previous column method (original / interior / two + noise) | Spatial mask, same detector | Spatially adapted detector |
| --- | --- | --- | --- |
| Highland / Reiner (24 poses) | 23 / 3 / 1 | 23 / 18 / 10 | 23 / 21 / 11 |
| March Impact (16 poses) | 14 / 0 / 1 | 14 / 5 / 3 | 14 / 9 / 5 |

The interior rectangle covered 2,016 of 9,216 pixels; the two blocks
covered 2,448 before any additional pixels inferred missing from image
noise. The median usable pixel counts across both regions were 7,200 and
6,768 for these respective conditions. The column method treated all
9,216 pixels as visible in the median frame.

The adapted detector also recovered usable crater detections. In
Highland/Reiner, for example, the median retained circle count for the
interior-block condition rose from two (column pipeline) to fourteen
(spatially adapted); in the combined condition it rose from two to 14.5.

## Missing-crater hypothesis

The detected-plus-missing score did not strictly improve over detected-only
fusion in any region, condition or pipeline. At the same time, the shared
reliability score found one extra correct estimate in the combined
Highland/Reiner and March interior-obstruction cases for the spatial
navigation-only comparison (24 vs 23 out of 40). This is one observation,
not evidence of a consistent advantage from missing craters. The adapted
pipeline found 30/40 either way.

## Reproduce

```sh
make spatial-replay NUMPY_PYTHON=python3
make spatial-sanitize NUMPY_PYTHON=python3
make spatial-inspector NUMPY_PYTHON=python3
open build/spatial-inspector.html  # macOS
```

The offline replay restores the lunar map fixtures, regenerates the images,
checks their SHA-256 hashes, restores recorded detector circles, verifies
the observable pixel counts across the detector preparation and navigation,
and compares measured pose rows with the archived result files. The full
sanitizer replay checks the same evaluations for invalid memory access and
undefined operations. No model download is required. The full replay and all 18 sanitizer evaluations passed on the development Mac; all 2,520 measured case rows and all 360 mask-count rows matched the archived results byte for byte. The expanded viewer also passed its 5,040 case checks.

[Frozen protocol](spatial-visibility-protocol.md) ·
[Complete paired results](../results/spatial-visibility/spatial-summary.json) ·
[Case rows and detector provenance](../results/spatial-visibility/)

## Limitations

All poses were generated from planar lunar images; these are newly sampled
poses at already examined locations, not additional geographic holdouts or
independent spacecraft trajectories. The method recognizes artificial
digitally zero regions, not natural shadows, translucent obstructions,
or nonzero corruption. A real dark region saturated at zero can be
incorrectly masked. The adapted detector is not newly trained and its
probability model was not recalibrated for the changed image preparation.
Even the improved version recovered only 16/40 poses in the combined
stress condition, so it remains far from flight readiness.
