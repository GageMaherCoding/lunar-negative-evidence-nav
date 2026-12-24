# Research history

## Research question and experiments

**Negative evidence** means information provided by an observation that is absent. The proposed contribution is to decide how much weight to give missing craters based on lighting, crater geometry, and sensor reliability. Crater-based navigation and negative evidence are established research areas independently; the novelty of this particular combination still needs a literature review and external evaluation.

A correct **pose** means a sufficiently accurate estimate of the camera's position, rotation, and scale. Scale describes how much map area appears in the camera view. The current system estimates those four values on a flat map, rather than estimating a full three-dimensional spacecraft trajectory.

### 1. Does missing evidence help at all?

The first experiment used simulated crater observations to compare four scoring methods. Each candidate location predicted whether a crater should be detected at 12 possible positions. A detected crater contributed log(p) to the score, where p is its predicted detection probability. A missed crater contributed log(1-p) only when the method used negative evidence.

| Method | Normal conditions | Low exposure | Incorrect visibility model |
| --- | ---: | ---: | ---: |
| Fixed probability, detected craters only | 32.14% | 10.00% | 32.14% |
| Fixed probability, including misses | 62.53% | 33.50% | 62.53% |
| Lighting-dependent probability, detected craters only | 64.99% | 34.00% | 40.64% |
| Lighting-dependent probability, including misses | 78.89% | 44.55% | 42.66% |

Each condition used 10,000 simulated scenes with a fixed random seed. Tied estimates counted as unresolved. Under normal conditions, including misses improved the correct-estimate rate by 13.90 percentage points compared with using detected craters alone. It also increased wrong accepted estimates from 0.99% to 1.83% at the same score threshold, while accepting more estimates overall. That is not evidence of improved safety at equal availability. [Experiment details](experiment.md)

### 2. Match actual lunar photographs

We compared 128 camera-sized crops from real images of the same terrain taken on different orbital passes. Comparing the direction of changes in brightness, rather than brightness itself, helped when sunlight changed. On one opposite-sunlight Apollo 17 pair, it found the correct map location within four pixels on 30/32 crops, compared with 5/32 for ordinary brightness correlation.

We also fitted a model that predicts whether a known crater will be detected based on its size and the sunlight angle. The **Brier score** measures how close predicted probabilities are to actual outcomes; lower is better. Adding sunlight angle improved the score on a separate King Ejecta tile from 0.1811 to 0.1744. Missing-crater ranking still did not beat detected-crater-only ranking or the strongest image method. [Image matching](retrieval-results.md) · [Detection model and ranking](ranking-results.md) · [Test protocol](real-imagery-protocol.md)

### 3. Account for sensor reliability

Several missed craters can come from the same degraded camera image rather than separate failures. We modeled a shared level of camera reliability so the system would not overinterpret correlated misses. On 20,000 new simulated mixed-exposure scenes, the number of incorrect estimates at 50% availability dropped from 2,869 to 2,549 (11.15% relative reduction, below the 20% target). Normal-condition accuracy decreased by 0.325 percentage points. [Protocol](reliability-protocol.md) · [Results](reliability-results.md)

### 4. Estimate an unknown camera position, rotation and scale

Instead of assuming the camera has the same orientation and scale as the map, we generated transformed views from alternate lunar passes and searched for all four pose values. The strongest brightness-change method recovered 27/64 poses; ordinary brightness correlation recovered 26/64, brightness-change magnitude 17/64, and a position-only search 1/64. All methods failed on the hardest opposite-sunlight Apollo 17 tile 22 pair. [Protocol](similarity-pose-protocol.md) · [Results](similarity-pose-results.md)

### 5. Use geometric relationships between craters

We developed a search that estimates the camera pose from pairs of crater positions and sizes, then checks how other craters line up. It recovered 14/16 correct poses on opposite-sunlight Apollo 17 tile 22 versus 4/16 for image matching at the same input size. Sparse Apollo 17 tile 59 had too few detected craters to produce valid candidate locations.

Including missing craters gave 41/64 correct estimates compared with 44/64 using detected craters only. A later analysis suggested that switching to image matching when no crater candidate exists could yield 53/64 correct estimates. [Protocol](crater-pose-protocol.md) · [Results](crater-pose-results.md)

### 6. Combine image and crater navigation

We tested that fallback idea on 128 newly generated camera poses over the same lunar sites. A missing-crater check rejected an estimate when the number of matched craters was unusually low for that location, then used image matching instead. This recovered ten additional poses in each of two deliberately degraded detector conditions, although image matching alone remained stronger under severe failures. [Protocol](hybrid-stress-protocol.md) · [Results](hybrid-stress-results.md)

### 7. Run the detector on generated camera frames

Earlier experiments transformed detections recorded on full images. We then used the existing NASA–IBM crater detector directly on 32 generated camera views, resizing them to the model's expected input size. The median number of detected crater circles increased from 5 to 22, yet the crater-first system fell from 26/32 correct estimates to 19/32; image matching alone achieved 25/32. More detections did not necessarily mean better navigation. [Protocol](frame-detector-protocol.md) · [Results](frame-detector-results.md)

### 8. Test camera image resizing

On 32 new camera frames, we compared resized images with images that preserved the original pixel scale and used padding to fit the detector's input. Preserving scale reduced the median number of detections from 21.5 to 2 and reduced the number of frames with a correct crater-based candidate from 24/32 to 16/32. The missing-crater check improved the padded approach from 20 to 23 correct poses, still behind image matching at 27. [Protocol](native-scale-protocol.md) · [Results](native-scale-results.md)

### 9. Learn detection probabilities from the camera-frame outputs

We refitted the probability model using detections from generated camera frames rather than full map tiles. On a new set of simulated camera poses, Brier scores improved from 0.2376 to 0.2161 on Apollo and 0.2127 to 0.1987 on King. However, including missing-crater evidence produced only 15/32 correct poses versus 22/32 for the detected-crater-only method, even though both received exactly the same possible locations and crater matches.

This demonstrates a distinction between predicting individual detection probabilities accurately and using those probabilities to choose the correct location. The next research question is how uncertainty about crater matches and unmatched detections should enter the navigation decision. [Protocol](frame-calibration-protocol.md) · [Results](frame-calibration-results.md)

### 10. Test on entirely new lunar regions

We acquired repeat photographs and crater maps from Highland Photom and Reiner Gamma, neither used to develop the navigation system. Three verified tiles produced 24 generated camera views. A fourth planned tile from March 17 Impact lacked complete image coverage and was excluded before scoring. The original image-only method got 20/24 camera poses correct, compared with 0/24 for all ordinary crater ranking methods and 1/24 for the missing-crater rejection rule.

An image-based **registration** check (aligning photographs with corresponding map coordinates) found a displacement of 6–8 pixels between the new photographs and their labeled crater maps. The measurement used a separate reference photograph, not detector output or known camera positions. It improved the crater-only method to 16/24 on the first sequence. On a fresh sequence of 24 poses at those same regions, correction raised the crater-only result from 0/24 to 20/24, compared with 19/24 when including missing evidence and 22/24 using images alone.

This establishes a substantial map-alignment effect on this dataset, not reliable superiority of negative evidence. The correction was investigated after the initial failure, and the fresh pose sequence uses the same inspected regions. [Frozen acquisition and evaluation](geographic-holdout-protocol.md) · [Alignment diagnostic protocol](geographic-registration-diagnostic-protocol.md) · [Full results and replay](geographic-holdout-results.md)

### 11. Let images constrain crater-based estimates

Instead of letting a crater match override the photograph, the new method creates a shared list of possible camera poses and keeps only those whose photographs agree closely with the map. It then uses crater scores to select a pose. On 24 new views of the already inspected tiles, all combined methods got 24/24 correct, including after removing approximately half the detections. Missing-crater ranking added no joint-success improvement over detected-only ranking. The standalone crater-only method fell from 23/24 to 18/24 under removal, and image-only remained at 19/24. [Frozen protocol](image-crater-fusion-protocol.md) · [Results and offline replay](image-crater-fusion-results.md)

### 12. Damage the camera images, not just the detector outputs

We added noise to the original 24 fusion views and separately blocked the middle third of each photo. Running the actual crater detector again reduced the median number of detections from 34 to 24 under noise and to one with the obstruction. Combined navigation recovered 11/24 and 3/24 poses, respectively. Missing evidence still did not outperform detected-only ranking. These failures show why a real system must distinguish absent terrain features from terrain that the sensor cannot see. [Protocol](fusion-camera-stress-protocol.md) · [Results and offline replay](fusion-camera-stress-results.md)

### 13. Validate the fixed combined method at a new geographic region

The two newly verified March 17 Impact tiles were not previously used to design or evaluate navigation. Before scoring, we froze the combined method and checked that the crater map aligns with both photographs. The gated detected-only method recovered 13/16 camera poses, compared with 8/16 for image matching alone. Missing-crater ranking recovered 12/16. The detector's upstream training may have included these tiles; it is the navigation system that was independently tested. [Protocol](second-geographic-holdout-protocol.md) · [Results and offline replay](second-geographic-holdout-results.md)

### 14. Distinguish missing terrain from missing observations

A digitally blank column contributes no reliable visual information. The visibility-aware method ignores image gradients near that column and skips expected craters whose outlines cross it. Smoothing both images reduced noise; excluding blank pixels from detector contrast preparation also improved detections on blocked images. On a fresh 24-pose sequence, ordinary fusion recovered 13/24 noisy and 4/24 blocked poses, versus 18/24 noisy with the unchanged detector and 18/24 blocked with an adapted detector. The exact-zero mask is a narrow artificial-corruption rule, not a real lunar shadow detector. Negative-evidence ranking still did not outperform detected-only ranking. [Protocol](visibility-aware-fusion-protocol.md) · [Results](visibility-aware-fusion-results.md)

### 15. Test the visibility treatment on a new region

The fixed visibility-aware system was applied to the two March 17 Impact tiles without tuning any settings. With the adapted detector, correct poses increased from 4/16 to 10/16 under noise and from 2/16 to 10/16 with an obstruction, while remaining 13/16 on original images. The version without detector adaptation improved stressed results but lost one clean success. Missing-crater scoring did not outperform detected-only scoring. [Results and offline replay](second-geographic-visibility-results.md)

### 16. Can missing craters signal an unreliable estimate?

We kept the selected camera location fixed and compared six ways to decide which estimates to distrust. When accepting the same number of estimates (90 of 120 repeated-condition trials), ranking by detected craters alone accepted seven wrong estimates. Adding missing evidence accepted nine wrong estimates. A missing-crater penalty alone accepted 25 wrong estimates. This retrospective comparison does not validate a real-time confidence threshold. [Confidence comparison](pose-confidence-results.md)

### 17. Expand the camera mask beyond blank columns

On forty fresh poses over the five previously examined tiles, the spatial mask and adapted detector recovered 30/40 poses with an interior block versus 3/40 for the previous column-adapted method. With two blocks and noise it recovered 16/40 versus 2/40. All clean-image pose successes remained unchanged (37/40); missing-crater ranking still did not beat detected-only fusion. [Protocol](spatial-visibility-protocol.md) · [Results and offline replay](spatial-visibility-results.md)

### 18. Fit a single-frame confidence model

A simple logistic model fitted on the Highland/Reiner blank-column study accepted 94 correct and no incorrect estimates across 168 recorded test cases at a fixed estimated-probability cutoff of 0.8. Adding missing-crater features accepted 20 incorrect estimates and five more correct estimates; its apparent training improvement did not transfer. These test cases reuse 56 underlying generated camera poses. The cutoff is not a validated safety rate. [Protocol](calibrated-confidence-protocol.md) · [Results](calibrated-confidence-results.md)

### 19. Track a moving camera through complete loss of imagery

Ten new nine-frame sequences on the five previously studied tiles tested a
shrinking flat-map camera footprint, digital obstructions, added noise, and
complete camera blackout. At the frozen confidence cutoff, detected-crater
tracking with a two-frame simulated-motion fallback emitted 62 correct and
zero wrong estimates, withholding 28. Raw camera navigation emitted 58
correct, 22 wrong and ten unavailable. Seven of ten blackout frames received
correct motion-only estimates. Adding missing-crater confidence features
failed the predefined criterion (62 correct, 12 wrong). One nine-frame
Reiner sequence remained unavailable throughout. [Protocol](trajectory-protocol.md) ·
[Results and replay](trajectory-results.md)
