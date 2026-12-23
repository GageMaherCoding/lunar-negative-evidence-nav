# Combining photographs and crater detections

## Result in plain language

The old system either chose a location using photographs or chose one using
craters. Sometimes the crater estimate was wrong even when the photograph
was correct. The new system proposes locations using both, checks which
locations agree with the photograph, and only then uses crater evidence to
choose among them.

In 24 new generated camera views of the previously inspected Highland and
Reiner regions, the combined approach recovered **24/24** poses (position,
rotation and scale), compared with **19/24** for the original image matcher
and **23/24** for crater matching alone. It still recovered 24/24 when every
other detection was removed, whereas crater matching alone recovered 18/24.
These are generated views of real lunar photographs, not spacecraft flight
measurements or a new geographic holdout. See the [frozen test plan](image-crater-fusion-protocol.md).

## Measured outcomes

A pose counts as correct only when the center is within 4 map pixels,
rotation within 7.5 degrees, and scale (map area visible in the camera) within
12.5% of the known generated pose. There are 24 paired poses in each column;
the same image and truth are used in both conditions.

| Method | Original detector | Every other detection removed |
| --- | ---: | ---: |
| Original image matcher | 19/24 | 19/24 |
| Craters detected only | 23/24 | 18/24 |
| Craters detected and missing | 22/24 | 14/24 |
| Image selection from expanded candidate set | 24/24 | 23/24 |
| Image gate + detected craters | 24/24 | 24/24 |
| Image gate + detected and missing craters | 24/24 | 24/24 |
| Image gate + shared camera reliability | 24/24 | 24/24 |

The image gate admits candidate locations with image similarity within 0.02
of the best photographic match. It is a fixed heuristic (a rule based on
similarity), not a calibrated probability. Using crater geometry to propose
additional poses accounted for all five recovered poses with original
observations. With the reduced observations, using crater scores within the
gate recovered one further pose beyond image selection from the expanded
candidate set. All three gated methods recovered five more poses than the
original image matcher without losing any of its correct estimates.

On the original observations, median center error fell from 2.30 pixels for
the original image matcher to 1.07 pixels for gated detected-only ranking;
median rotation error fell from 1.98° to 0.95°, and median scale error from
5.42% to 0.89%. Image selection alone from the expanded candidate set had a
slightly smaller median center error (0.92 pixels). Gated detected-only and
gated detected-plus-missing ranking had the same joint success and median
errors in both conditions. This **does not meet the frozen negative-evidence
criterion**: missing-crater ranking must strictly improve on detected-only
ranking. Our comparator shares the candidate set, including candidates
proposed using missing evidence, so this isolates the effect of missing
craters in the final ranking rather than removing them from the entire
pipeline.

### Results by tile (correct out of eight)

| Tile | Image only | Original combined | Combined with reduced detections |
| --- | ---: | ---: | ---: |
| Highland 199 | 7/8 | 8/8 | 8/8 |
| Highland 214 | 8/8 | 8/8 | 8/8 |
| Reiner 401 | 4/8 | 8/8 | 8/8 |

The image-only difficulty was concentrated in Reiner, where crater proposals
provided complementary geometric information. Both removal and original
conditions have exactly the same camera poses. They are not 48 independent
poses, and detector removal does not simulate changes to the photograph.

## Replay the experiment

The recorded detector observations and checksummed photograph fixture let
readers reproduce the scoring without downloading the pretrained detector.
Install NumPy in the Python environment used below, then run:

```sh
make fusion-replay NUMPY_PYTHON=python3
make check
```

The replay verifies the previous alignment audit, generates exactly the 24
new views, replays the new circles, and compares the case file and summary
with those committed to the repository. To additionally check for invalid
memory access during the full evaluation, run `make fusion-data-sanitize
NUMPY_PYTHON=python3`.

- [Recorded cases](../results/image-crater-fusion/fusion-cases.csv)
- [Measured summary and paired gains/losses](../results/image-crater-fusion/fusion-summary.json)
- [Detector outputs](../results/image-crater-fusion/frame-observations.csv)
- [Detector provenance](../results/image-crater-fusion/frame-detector-provenance.json)

The full replay and sanitizer evaluation passed on the development Mac; all
336 case rows matched the recorded output byte for byte after the memory
checks. The existing `make check` suite also passed.

## What remains

The results support combining geometric proposals and photographic evidence,
not the superiority of negative evidence. Another independent geographic
region is needed: freeze the new technique and test it without modifying the
gate or proposal count after inspection. Also test image noise, occlusion,
and illumination changes by running the detector on the altered frames, not
just deleting detections afterward. The present map and camera are planar;
a flight system would require an elevation model and physical camera model.
