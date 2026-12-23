#!/bin/sh
# Called after replaying the checksummed camera fixtures.
set -eu
benchmark=${FUSION_BENCHMARK:-./build/fusion_benchmark}
for study in highland_reiner march_impact spatial_highland spatial_march; do
 case "$study" in
  highland_reiner) data=build/geographic-alignment-replay/data;root=build/visibility-study-replay;recorded=results/visibility-aware-fusion;mode=--visible;seed=20270208;tiles=3;conditions="original noise occlusion" ;;
  march_impact) data=build/second-geographic-replay/aligned;root=build/second-visibility-replay;recorded=results/second-geographic-visibility;mode=--visible;seed=20270207;tiles=2;conditions="original noise occlusion" ;;
  spatial_highland) data=build/geographic-alignment-replay/data;root=build/spatial-replay/highland_reiner;recorded=results/spatial-visibility/highland_reiner;mode=--spatial;seed=20270209;tiles=3;conditions="original interior double_noise" ;;
  spatial_march) data=build/second-geographic-replay/aligned;root=build/spatial-replay/march_impact;recorded=results/spatial-visibility/march_impact;mode=--spatial;seed=20270209;tiles=2;conditions="original interior double_noise" ;;
 esac
 for cond in $conditions; do
  "$benchmark" "$data" "$root/adapted/$cond" "$cond" "$mode" --seed "$seed" --tiles "$tiles" --confidence-models results/calibrated-confidence/confidence-models.tsv
  cmp "$root/adapted/$cond/fusion-cases.csv" "$recorded/adapted/$cond/fusion-cases.csv"
 done
done
python3 scripts/confidence_transfer_replay.py results/calibrated-confidence/calibrated-confidence-summary.json build/confidence-models.tsv \
 --study build/visibility-study-replay results/visibility-aware-fusion original noise occlusion \
 --study build/second-visibility-replay results/second-geographic-visibility original noise occlusion \
 --study build/spatial-replay/highland_reiner results/spatial-visibility/highland_reiner original interior double_noise \
 --study build/spatial-replay/march_impact results/spatial-visibility/march_impact original interior double_noise
cmp results/calibrated-confidence/confidence-models.tsv build/confidence-models.tsv
