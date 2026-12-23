# How the combined navigation method handles damaged images

In the [preceding fusion experiment](image-crater-fusion-results.md), combining
photographic matches with crater geometry recovered 24/24 simulated camera
poses even after removing approximately half the detected craters. That was a
useful but limited test: the photographs themselves had not deteriorated.
This follow-up ran the actual detector on the altered photographs.

We used the same 24 generated camera poses across Highland and Reiner, the
same map alignment, and the same fixed scoring rule. For each camera view we
created two independent image variants: additive noise relative to its
contrast, and a solid black obstruction across its middle third. These are
artificial stresses of real lunar imagery, not realistic models of a space
camera or lunar shadows. No method was tuned after seeing the measurements.
[Protocol](fusion-camera-stress-protocol.md)

| Method | Original | Added noise | Middle third blocked |
| --- | ---: | ---: | ---: |
| Image matching | 19/24 | 3/24 | 1/24 |
| Detected craters | 23/24 | 10/24 | 3/24 |
| Detected and missing craters | 22/24 | 10/24 | 2/24 |
| Image selection from expanded candidates | 24/24 | 10/24 | 1/24 |
| Image gate + detected craters | 24/24 | 11/24 | 3/24 |
| Image gate + detected and missing craters | 24/24 | 11/24 | 3/24 |
| Image gate + shared reliability | 24/24 | 11/24 | 3/24 |
| Median number of detected craters | 34 | 24 | 1 |

A correct **pose** is a camera estimate within 4 map pixels of the known
center, 7.5 degrees of rotation, and 12.5% of scale. The median detected
count includes potentially false detections, not just correctly identified
craters. Each column measures the same 24 camera poses.

The combined method recovered eight more correct poses than the noisy-image
baseline (without losing any correctly estimated pose), and two more than
image matching with the blocked image. However, it still failed on 13/24
noisy and 21/24 obstructed views. On the blocked images, half the frames had
at most one detection (median 1). With so few crater observations, the
geometric search often cannot produce useful alternatives.

## Where the combined method succeeded (out of eight)

| Tile | Original | Added noise | Middle third blocked |
| --- | ---: | ---: | ---: |
| Highland 199 | 8/8 | 8/8 | 1/8 |
| Highland 214 | 8/8 | 2/8 | 2/8 |
| Reiner 401 | 8/8 | 1/8 | 0/8 |

These results use the gated detected-and-missing-craters method; gated
detected-only and shared-reliability methods had the same joint-success
counts by tile. Missing-crater ranking did not meet the frozen criterion of
beating detected-only ranking under either stress. It also increased median
scale error from 13.23% to 21.00% under noise and from 29.90% to 33.36% under
obscuration. The system is not robust enough for actual navigation under
these degradation levels.

## Reproduce

The original and altered images can be reconstructed offline from the
checksummed geographic fixture. The actual detector outputs from the altered
images are included, so replay does not require the model checkpoint.

```sh
make camera-stress-replay NUMPY_PYTHON=python3
```

This recreates the original and corrupted camera rasters, verifies the
altered raster hashes match the detector provenance, replays the recorded
circles, evaluates all seven methods, and compares every case and aggregate
summary against committed results. `make camera-stress-sanitize
NUMPY_PYTHON=python3` additionally checks for invalid memory access and
undefined operations during the evaluation. NumPy is needed for the earlier
alignment replay; the corruption script requires only the Python standard
library.

[Measured summary](../results/fusion-camera-stress/stress-summary.json) ·
[Noise cases](../results/fusion-camera-stress/noise/fusion-cases.csv) ·
[Obscuration cases](../results/fusion-camera-stress/occlusion/fusion-cases.csv)

On the development Mac, `make check`, the full replay including the image
hash checks, and both full sanitizer evaluations passed. All 336 stressed
case rows reproduced byte for byte.

## Next step

A useful correction to investigate is distinguishing an absent crater from
an unobservable area of the camera: the black obstruction shouldn't be
interpreted as an ordinary observation of empty terrain. A mask that marks
invalid image pixels could inform both the image similarity metric and the
expected probability of detection. This requires a new, frozen experiment
with unknown or independently measured occlusion locations, not an assumption
that a real camera has a known perfect mask. A separate new lunar region is
still needed to test geographic generalization.
