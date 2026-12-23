# Distinguishing a missing crater from an obscured crater

The earlier stress tests revealed that the navigation system failed when the
camera image became noisy or a black obstruction hid part of the terrain.
The new method explicitly marks a digitally blank column as unobservable.
Craters whose expected outlines overlap the unobservable columns are not
counted as missing. The image matcher also ignores brightness changes near
those columns, and both images are lightly smoothed to reduce noise.

In a second version, the crater detector receives a separately prepared image:
invalid pixels are filled neutrally and contrast is calculated only from
visible terrain. The pretrained model and confidence cutoff are unchanged.
This is a narrow detection rule for a digital obstruction, not a general
shadow or obstacle detector. The system must infer the blank columns from
the image itself; it is not given the actual corruption location.

## Fresh camera poses in Highland and Reiner

Before scoring, we froze the smoothing rule, blank-column rule, pose seed,
image gate and detector settings. We generated 24 new camera views, each
with its clean, noisy, and middle-third-blocked versions. Both detector
adapters ran on the altered rasters. Every navigation variant used the same
quantized camera raster and known generated pose for measurement, not search.
These are fresh poses of previously examined locations.

| Method | Original | Added noise | Middle third blocked |
| --- | ---: | ---: | ---: |
| Ordinary image-only | 18/24 | 3/24 | 1/24 |
| Ordinary image + crater fusion (detected-only) | 21/24 | 13/24 | 4/24 |
| Visibility-aware image-only | 20/24 | 13/24 | 13/24 |
| Visibility-aware fusion, unchanged detector | 21/24 | **18/24** | 15/24 |
| Visibility-aware fusion, adapted detector | 21/24 | 17/24 | **18/24** |

![Measured robustness comparison on Highland/Reiner and March Impact](../results/visibility-aware-fusion/robustness-comparison.png)

Both visibility-aware variants meet the frozen robustness criterion: improve
noisy and obstructed success over ordinary fusion without lowering clean
success. They accomplish this in different ways. With ordinary detector
outputs, image smoothing and ignoring false obstruction edges deliver most of
the gain. Adapting the detector raises its median retained-observation count
from 1 to 9 in obscured views and recovers three additional poses compared
with unchanged-detector visibility-aware fusion. Under noise, the adapted
detector produced a median 38 retained observations versus 19 from the ordinary
detector, but recovered one fewer pose; more detections are not necessarily
more accurate detections.

### Does missing-crater evidence help?

| Variant | Detected-only: clean / noise / blocked | Detected + missing: clean / noise / blocked |
| --- | --- | --- |
| Ordinary | 21 / 13 / 4 | 21 / 12 / 4 |
| Visibility-aware, unchanged detector | 21 / 18 / 15 | 21 / 17 / 15 |
| Visibility-aware, adapted detector | 21 / 17 / 18 | 21 / 17 / 18 |

Each number is out of 24. Correctly excluding unobservable craters is an
important modeling improvement, but including missing-crater likelihood
terms still does not beat ranking detected craters alone. The prototype
has not established superiority of its original negative-evidence
hypothesis. The complete summary includes the shared reliability comparator,
paired gains/losses, center/rotation/scale errors, and per-tile counts.

## Why masking matters

A blank region of a digital image should not be interpreted as terrain with
no craters. Consider an expected crater crossing the blocked strip: its
outline is not fully observable. The system now omits it from both expected
and matched crater counts rather than penalizing a location for failing to
detect that crater. The gradient matcher omits samples whose neighborhood
would overlap the strip. This prevents the artificial strip boundary from
becoming a misleading terrain edge. Image smoothing reduces random
pixel-level difference without using ground truth coordinates.

## Reproduce

```sh
make visibility-replay NUMPY_PYTHON=python3
```

The replay restores the checksummed geographic fixture, replays the original
alignment test, generates the 24 new 16-bit views and the two deterministic
image-damage conditions, verifies that all image hashes match the detector
provenance, and replays recorded detector circles. The full model checkpoint
is not needed. `make visibility-sanitize NUMPY_PYTHON=python3` additionally
runs the full scoring under invalid-memory-access and undefined-operation
checks. The optional Python adapter unit test uses NumPy and Pillow from
the companion environment (`make visibility-adapter-test`).

[Frozen visibility protocol](visibility-aware-fusion-protocol.md) ·
[Full paired summary](../results/visibility-aware-fusion/visibility-summary.json) ·
[Case files and detector provenance](../results/visibility-aware-fusion/)

The full replay, the Python adapter checks, and all nine sanitizer
evaluations passed on the development Mac. All 1,512 measured case rows
were byte-identical to the recorded results.

## Limitations

The exact-zero column heuristic detects the digital mask in this experiment,
not arbitrary natural obstacles, dark terrain, or physically rendered
shadows. Blurring can reduce real crater detail. The geometry is a flat map,
and the pretrained detector's visible-terrain detection probabilities are
not recalibrated for the changed adapter. The three variants and all three
conditions use identical poses; these are paired observations, not 72
independent views. Trustworthy physical navigation would require measured
camera noise, detection of arbitrary missing image regions, confidence
estimation, an elevation model, and independent imaging locations.
