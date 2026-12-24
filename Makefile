CXX = clang++
CPPFLAGS = -Iinclude
CXXFLAGS = -std=c++20 -O2 -Wall -Wextra -Wpedantic -Wconversion -Wshadow -Werror
CORE = src/scoring.cpp include/lunar/scoring.hpp
SYNTHETIC = src/synthetic.cpp include/lunar/synthetic.hpp

.PHONY: all test sanitize experiment check clean
all: build/experiment build/scoring_test

build:
	mkdir -p build

build/experiment: src/experiment.cpp $(CORE) $(SYNTHETIC) | build
	$(CXX) $(CPPFLAGS) $(CXXFLAGS) src/scoring.cpp src/synthetic.cpp src/experiment.cpp -o $@

build/scoring_test: tests/scoring_test.cpp $(CORE) | build
	$(CXX) $(CPPFLAGS) $(CXXFLAGS) src/scoring.cpp tests/scoring_test.cpp -o $@

test: build/scoring_test
	./build/scoring_test

sanitize: | build
	$(CXX) $(CPPFLAGS) $(CXXFLAGS) -g -fsanitize=address,undefined -fno-omit-frame-pointer src/scoring.cpp tests/scoring_test.cpp -o build/scoring_test_san
	./build/scoring_test_san
	$(CXX) $(CPPFLAGS) $(CXXFLAGS) -g -fsanitize=address,undefined -fno-omit-frame-pointer src/scoring.cpp src/synthetic.cpp src/experiment.cpp -o build/experiment_san
	./build/experiment_san > /dev/null

experiment: build/experiment
	./build/experiment > build/results.json
	{ printf 'window.EXPERIMENT_RESULTS = '; cat build/results.json; printf ';\n'; } > build/results.js
	cat build/results.json

check: test sanitize experiment

clean:
	rm -rf build

REGISTRATION = src/registration.cpp src/pgm.cpp include/lunar/registration.hpp include/lunar/pgm.hpp src/image_features.hpp
REPEAT_DATA = src/repeat_data.cpp include/lunar/repeat_data.hpp
.PHONY: retrieval
all: build/retrieve_repeat build/registration_test

build/registration_test: tests/registration_test.cpp $(REGISTRATION) | build
	$(CXX) $(CPPFLAGS) $(CXXFLAGS) src/registration.cpp src/pgm.cpp tests/registration_test.cpp -o $@

build/retrieve_repeat: src/retrieve_repeat.cpp $(REGISTRATION) $(REPEAT_DATA) | build
	$(CXX) $(CPPFLAGS) $(CXXFLAGS) src/registration.cpp src/pgm.cpp src/repeat_data.cpp src/retrieve_repeat.cpp -o $@

retrieval: build/retrieve_repeat
	./build/retrieve_repeat data build/repeat

test: registration-test
.PHONY: registration-test registration-sanitize
registration-test: build/registration_test
	./build/registration_test

sanitize: registration-sanitize
registration-sanitize: | build
	$(CXX) $(CPPFLAGS) $(CXXFLAGS) -g -fsanitize=address,undefined -fno-omit-frame-pointer src/registration.cpp src/pgm.cpp tests/registration_test.cpp -o build/registration_test_san
	./build/registration_test_san

check: build/retrieve_repeat

LANDMARKS = src/landmarks.cpp include/lunar/landmarks.hpp
RELIABILITY = src/reliability.cpp include/lunar/reliability.hpp
RANK_SOURCES = src/scoring.cpp src/registration.cpp src/pgm.cpp src/repeat_data.cpp src/landmarks.cpp src/reliability.cpp src/rank_repeat.cpp
.PHONY: landmark-test landmark-sanitize rank-repeat
all: build/rank_repeat build/landmarks_test
build/landmarks_test: tests/landmarks_test.cpp $(LANDMARKS) $(CORE) | build
	$(CXX) $(CPPFLAGS) $(CXXFLAGS) src/scoring.cpp src/landmarks.cpp tests/landmarks_test.cpp -o $@

build/rank_repeat: src/repeat_calibration.hpp $(RANK_SOURCES) $(CORE) $(REGISTRATION) $(REPEAT_DATA) $(LANDMARKS) $(RELIABILITY) | build
	$(CXX) $(CPPFLAGS) $(CXXFLAGS) $(RANK_SOURCES) -o $@

rank-repeat: build/rank_repeat
	./build/rank_repeat data build/repeat

landmark-test: build/landmarks_test
	./build/landmarks_test

landmark-sanitize: | build
	$(CXX) $(CPPFLAGS) $(CXXFLAGS) -g -fsanitize=address,undefined -fno-omit-frame-pointer src/scoring.cpp src/landmarks.cpp tests/landmarks_test.cpp -o build/landmarks_test_san
	./build/landmarks_test_san

test: landmark-test
sanitize: landmark-sanitize
check: build/rank_repeat

.PHONY: repeat-check
repeat-check: retrieval rank-repeat
	python3 scripts/validate_repeat.py data build/repeat
	python3 scripts/summarize_retrieval.py build/repeat/retrieval.csv build/repeat/retrieval-summary.json
	python3 scripts/summarize_rankings.py build/repeat build/repeat/ranking-summary.json

.PHONY: reliability-experiment reliability-test reliability-sanitize
all: build/reliability_experiment build/reliability_test
build/reliability_experiment: src/reliability_experiment.cpp $(CORE) $(SYNTHETIC) $(RELIABILITY) | build
	$(CXX) $(CPPFLAGS) $(CXXFLAGS) src/scoring.cpp src/synthetic.cpp src/reliability.cpp src/reliability_experiment.cpp -o $@

build/reliability_test: tests/reliability_test.cpp $(CORE) $(RELIABILITY) | build
	$(CXX) $(CPPFLAGS) $(CXXFLAGS) src/scoring.cpp src/reliability.cpp tests/reliability_test.cpp -o $@

reliability-experiment: build/reliability_experiment
	./build/reliability_experiment > build/reliability.csv

reliability-test: build/reliability_test
	./build/reliability_test

reliability-sanitize: | build
	$(CXX) $(CPPFLAGS) $(CXXFLAGS) -g -fsanitize=address,undefined -fno-omit-frame-pointer src/scoring.cpp src/reliability.cpp tests/reliability_test.cpp -o build/reliability_test_san
	./build/reliability_test_san
	$(CXX) $(CPPFLAGS) $(CXXFLAGS) -g -fsanitize=address,undefined -fno-omit-frame-pointer src/scoring.cpp src/synthetic.cpp src/reliability.cpp src/reliability_experiment.cpp -o build/reliability_experiment_san
	./build/reliability_experiment_san > build/reliability-sanitized.csv

test: reliability-test
sanitize: reliability-sanitize
check: reliability-experiment

.PHONY: repeat-sanitize repeat-reproduce
repeat-sanitize: | build
	$(CXX) $(CPPFLAGS) $(CXXFLAGS) -g -fsanitize=address,undefined -fno-omit-frame-pointer $(RANK_SOURCES) -o build/rank_repeat_san
	./build/rank_repeat_san data build/repeat-sanitized
	cmp build/repeat/rankings.csv build/repeat-sanitized/rankings.csv
	cmp build/repeat/latent_replay.csv build/repeat-sanitized/latent_replay.csv

repeat-reproduce: rank-repeat
	./build/rank_repeat data build/repeat-reproduction
	cmp build/repeat/models.csv build/repeat-reproduction/models.csv
	cmp build/repeat/calibration.csv build/repeat-reproduction/calibration.csv
	cmp build/repeat/rankings.csv build/repeat-reproduction/rankings.csv
	cmp build/repeat/candidate_evidence.csv build/repeat-reproduction/candidate_evidence.csv
	cmp build/repeat/latent_replay.csv build/repeat-reproduction/latent_replay.csv

.PHONY: inspector
inspector: repeat-check
	python3 scripts/build_inspector.py data build/repeat docs/repeat-inspector-template.html build/repeat/inspector.html

POSE = src/pose.cpp include/lunar/pose.hpp include/lunar/visibility.hpp
POSE_SOURCES = src/registration.cpp src/pgm.cpp src/repeat_data.cpp src/synthetic.cpp src/scoring.cpp src/pose.cpp src/pose_benchmark.cpp
.PHONY: pose-benchmark pose-test pose-sanitize
all: build/pose_benchmark build/pose_test

build/pose_test: tests/pose_test.cpp $(POSE) $(REGISTRATION) | build
	$(CXX) $(CPPFLAGS) $(CXXFLAGS) src/registration.cpp src/pose.cpp tests/pose_test.cpp -o $@

build/pose_benchmark: $(POSE_SOURCES) $(POSE) $(REGISTRATION) $(REPEAT_DATA) $(SYNTHETIC) $(CORE) | build
	$(CXX) $(CPPFLAGS) $(CXXFLAGS) $(POSE_SOURCES) -o $@

pose-benchmark: build/pose_benchmark
	./build/pose_benchmark data build/repeat

pose-test: build/pose_test
	./build/pose_test

pose-sanitize: | build
	$(CXX) $(CPPFLAGS) $(CXXFLAGS) -g -fsanitize=address,undefined -fno-omit-frame-pointer src/registration.cpp src/pose.cpp tests/pose_test.cpp -o build/pose_test_san
	./build/pose_test_san

test: pose-test
sanitize: pose-sanitize
check: build/pose_benchmark

# Local-data verification; the PGM archives are intentionally not tracked in Git.
.PHONY: pose-check pose-reproduce pose-data-sanitize
pose-check: pose-benchmark
	./build/pose_benchmark data build/repeat --same-pass
	python3 scripts/summarize_pose.py build/repeat build/pose-stable

pose-reproduce: pose-check
	./build/pose_benchmark data build/pose-reproduction
	./build/pose_benchmark data build/pose-reproduction --same-pass
	python3 scripts/summarize_pose.py build/pose-reproduction build/pose-reproduced
	cmp build/pose-stable/pose-cases.csv build/pose-reproduced/pose-cases.csv
	cmp build/pose-stable/pose-same-pass.csv build/pose-reproduced/pose-same-pass.csv
	cmp build/pose-stable/pose-summary.json build/pose-reproduced/pose-summary.json

pose-data-sanitize: | build
	$(CXX) $(CPPFLAGS) $(CXXFLAGS) -g -fsanitize=address,undefined -fno-omit-frame-pointer $(POSE_SOURCES) -o build/pose_benchmark_san
	./build/pose_benchmark_san data build/pose-sanitized
	./build/pose_benchmark_san data build/pose-sanitized --same-pass
	python3 scripts/summarize_pose.py build/pose-sanitized build/pose-sanitized-stable

.PHONY: pose-inspector
pose-inspector: pose-check
	python3 scripts/build_pose_inspector.py data build/pose-stable docs/pose-inspector-template.html build/repeat/pose-inspector.html

CRATER_POSE = src/crater_pose.cpp include/lunar/crater_pose.hpp
CRATER_POSE_COMMON = src/scoring.cpp src/landmarks.cpp src/reliability.cpp src/registration.cpp src/pose.cpp src/crater_pose.cpp
CRATER_POSE_SOURCES = $(CRATER_POSE_COMMON) src/pgm.cpp src/repeat_data.cpp src/synthetic.cpp src/crater_pose_benchmark.cpp
CRATER_POSE_DEPS = $(CRATER_POSE) $(POSE) $(REGISTRATION) $(CORE) $(RELIABILITY) $(LANDMARKS) $(REPEAT_DATA) $(SYNTHETIC) src/repeat_calibration.hpp

.PHONY: crater-pose-test crater-pose-sanitize crater-pose-benchmark
all: build/crater_pose_test build/crater_pose_benchmark
build/crater_pose_test: tests/crater_pose_test.cpp $(CRATER_POSE_DEPS) | build
	$(CXX) $(CPPFLAGS) $(CXXFLAGS) $(CRATER_POSE_COMMON) tests/crater_pose_test.cpp -o $@

build/crater_pose_benchmark: $(CRATER_POSE_SOURCES) $(CRATER_POSE_DEPS) | build
	$(CXX) $(CPPFLAGS) $(CXXFLAGS) $(CRATER_POSE_SOURCES) -o $@

crater-pose-test: build/crater_pose_test
	./build/crater_pose_test

crater-pose-sanitize: | build
	$(CXX) $(CPPFLAGS) $(CXXFLAGS) -g -fsanitize=address,undefined -fno-omit-frame-pointer $(CRATER_POSE_COMMON) tests/crater_pose_test.cpp -o build/crater_pose_test_san
	./build/crater_pose_test_san

crater-pose-benchmark: build/crater_pose_benchmark
	./build/crater_pose_benchmark data build/crater-pose

test: crater-pose-test
sanitize: crater-pose-sanitize
check: build/crater_pose_benchmark

.PHONY: crater-pose-check crater-pose-reproduce crater-pose-data-sanitize
crater-pose-check: crater-pose-benchmark
	python3 scripts/summarize_crater_pose.py build/crater-pose/crater-pose-cases.csv build/crater-pose-stable

crater-pose-reproduce: crater-pose-check
	./build/crater_pose_benchmark data build/crater-pose-reproduction
	python3 scripts/summarize_crater_pose.py build/crater-pose-reproduction/crater-pose-cases.csv build/crater-pose-reproduced
	cmp build/crater-pose-stable/crater-pose-cases.csv build/crater-pose-reproduced/crater-pose-cases.csv
	cmp build/crater-pose-stable/crater-pose-summary.json build/crater-pose-reproduced/crater-pose-summary.json

crater-pose-data-sanitize: crater-pose-check
	$(CXX) $(CPPFLAGS) $(CXXFLAGS) -g -fsanitize=address,undefined -fno-omit-frame-pointer $(CRATER_POSE_SOURCES) -o build/crater_pose_benchmark_san
	./build/crater_pose_benchmark_san data build/crater-pose-sanitized
	python3 scripts/summarize_crater_pose.py build/crater-pose-sanitized/crater-pose-cases.csv build/crater-pose-sanitized-stable
	cmp build/crater-pose-stable/crater-pose-cases.csv build/crater-pose-sanitized-stable/crater-pose-cases.csv
	cmp build/crater-pose-stable/crater-pose-summary.json build/crater-pose-sanitized-stable/crater-pose-summary.json

HYBRID_SOURCES = $(CRATER_POSE_COMMON) src/pgm.cpp src/repeat_data.cpp src/synthetic.cpp src/hybrid_stress.cpp
.PHONY: hybrid-stress
build/hybrid_stress: $(HYBRID_SOURCES) $(CRATER_POSE_DEPS) | build
	$(CXX) $(CPPFLAGS) $(CXXFLAGS) $(HYBRID_SOURCES) -o $@

all: build/hybrid_stress
check: build/hybrid_stress
hybrid-stress: build/hybrid_stress
	./build/hybrid_stress data build/hybrid

.PHONY: hybrid-check hybrid-reproduce hybrid-data-sanitize
hybrid-check: hybrid-stress
	python3 scripts/summarize_hybrid.py build/hybrid/hybrid-cases.csv build/hybrid-stable

hybrid-reproduce: hybrid-check
	./build/hybrid_stress data build/hybrid-reproduction
	python3 scripts/summarize_hybrid.py build/hybrid-reproduction/hybrid-cases.csv build/hybrid-reproduced
	cmp build/hybrid-stable/hybrid-cases.csv build/hybrid-reproduced/hybrid-cases.csv
	cmp build/hybrid-stable/hybrid-summary.json build/hybrid-reproduced/hybrid-summary.json

hybrid-data-sanitize: hybrid-check
	$(CXX) $(CPPFLAGS) $(CXXFLAGS) -g -fsanitize=address,undefined -fno-omit-frame-pointer $(HYBRID_SOURCES) -o build/hybrid_stress_san
	./build/hybrid_stress_san data build/hybrid-sanitized
	python3 scripts/summarize_hybrid.py build/hybrid-sanitized/hybrid-cases.csv build/hybrid-sanitized-stable
	cmp build/hybrid-stable/hybrid-cases.csv build/hybrid-sanitized-stable/hybrid-cases.csv
	cmp build/hybrid-stable/hybrid-summary.json build/hybrid-sanitized-stable/hybrid-summary.json

.PHONY: hybrid-inspector
hybrid-inspector: pose-check hybrid-check
	python3 scripts/build_pose_inspector.py data build/pose-stable docs/pose-inspector-template.html build/repeat/hybrid-inspector.html --hybrid-results build/hybrid-stable

FRAME_SOURCES = $(CRATER_POSE_COMMON) src/pgm.cpp src/repeat_data.cpp src/synthetic.cpp src/frame_benchmark.cpp
.PHONY: frame-export frame-evaluate
build/frame_benchmark: $(FRAME_SOURCES) $(CRATER_POSE_DEPS) src/frame_case_io.hpp | build
	$(CXX) $(CPPFLAGS) $(CXXFLAGS) $(FRAME_SOURCES) -o $@

all: build/frame_benchmark
check: build/frame_benchmark
frame-export: build/frame_benchmark
	./build/frame_benchmark data build/frames export

frame-evaluate: build/frame_benchmark
	./build/frame_benchmark data build/frames evaluate

# The frozen observed circles allow pose reproduction without running PyTorch.
.PHONY: frame-replay frame-reproduce frame-data-sanitize
frame-replay: frame-export
	python3 scripts/infer_frame_detections.py build/frames --replay results/frame-observations.csv
	cp results/frame-observations.csv results/frame-detector-provenance.json build/frames/
	./build/frame_benchmark data build/frames evaluate
	python3 scripts/summarize_frame_detector.py build/frames build/frames/frame-summary.json

frame-reproduce: frame-replay
	cmp results/frame-cases.csv build/frames/frame-cases.csv
	cmp results/frame-summary.json build/frames/frame-summary.json
	./build/frame_benchmark data build/frames-reproduction export
	python3 scripts/infer_frame_detections.py build/frames-reproduction --replay results/frame-observations.csv
	cp results/frame-observations.csv results/frame-detector-provenance.json build/frames-reproduction/
	./build/frame_benchmark data build/frames-reproduction evaluate
	python3 scripts/summarize_frame_detector.py build/frames-reproduction build/frames-reproduction/frame-summary.json
	cmp results/frame-cases.csv build/frames-reproduction/frame-cases.csv
	cmp results/frame-summary.json build/frames-reproduction/frame-summary.json

frame-data-sanitize: frame-replay
	$(CXX) $(CPPFLAGS) $(CXXFLAGS) -g -fsanitize=address,undefined -fno-omit-frame-pointer $(FRAME_SOURCES) -o build/frame_benchmark_san
	./build/frame_benchmark_san data build/frames evaluate
	cmp results/frame-cases.csv build/frames/frame-cases.csv

.PHONY: scale-export scale-evaluate scale-replay scale-data-sanitize
scale-export: build/frame_benchmark
	./build/frame_benchmark data build/scale-resized export 20270128
	./build/frame_benchmark data build/scale-native export 20270128
	python3 scripts/test_frame_adapter.py

scale-evaluate: build/frame_benchmark
	./build/frame_benchmark data build/scale-resized evaluate 20270128
	./build/frame_benchmark data build/scale-native evaluate 20270128
	python3 scripts/summarize_frame_detector.py build/scale-resized build/scale-resized/frame-summary.json
	python3 scripts/summarize_frame_detector.py build/scale-native build/scale-native/frame-summary.json
	python3 scripts/summarize_scale_adapter.py build/scale-resized build/scale-native build/scale-summary.json

scale-replay: scale-export
	python3 scripts/infer_frame_detections.py build/scale-resized --replay results/native-scale/resized/frame-observations.csv
	python3 scripts/infer_frame_detections.py build/scale-native --replay results/native-scale/native/frame-observations.csv
	for variant in resized native; do cp results/native-scale/$$variant/frame-observations.csv results/native-scale/$$variant/frame-detector-provenance.json build/scale-$$variant/; done
	$(MAKE) scale-evaluate
	for variant in resized native; do cmp results/native-scale/$$variant/frame-cases.csv build/scale-$$variant/frame-cases.csv && cmp results/native-scale/$$variant/frame-summary.json build/scale-$$variant/frame-summary.json || exit 1; done
	cmp results/native-scale/scale-summary.json build/scale-summary.json

scale-data-sanitize: scale-replay
	$(CXX) $(CPPFLAGS) $(CXXFLAGS) -g -fsanitize=address,undefined -fno-omit-frame-pointer $(FRAME_SOURCES) -o build/frame_benchmark_san
	./build/frame_benchmark_san data build/scale-resized evaluate 20270128
	./build/frame_benchmark_san data build/scale-native evaluate 20270128
	cmp results/native-scale/resized/frame-cases.csv build/scale-resized/frame-cases.csv
	cmp results/native-scale/native/frame-cases.csv build/scale-native/frame-cases.csv

.PHONY: full-inspector
full-inspector: | build
	mkdir -p build/repeat
	python3 scripts/build_pose_inspector.py data results docs/pose-inspector-template.html build/repeat/full-inspector.html --hybrid-results results --frame-results results --scale-resized results/native-scale/resized --scale-native results/native-scale/native
	node scripts/test_pose_inspector.mjs build/repeat/full-inspector.html

FRAME_CALIBRATION_SOURCES = $(CRATER_POSE_COMMON) src/pgm.cpp src/repeat_data.cpp src/synthetic.cpp src/frame_calibration.cpp
.PHONY: frame-calibration
all: build/frame_calibration
check: build/frame_calibration
build/frame_calibration: $(FRAME_CALIBRATION_SOURCES) $(CRATER_POSE_DEPS) src/frame_case_io.hpp | build
	$(CXX) $(CPPFLAGS) $(CXXFLAGS) $(FRAME_CALIBRATION_SOURCES) -o $@
frame-calibration: build/frame_calibration
	./build/frame_calibration data build/frames build/calibrated-frames

.PHONY: frame-calibration-replay frame-calibration-data-sanitize
frame-calibration-replay: frame-export build/frame_calibration
	python3 scripts/infer_frame_detections.py build/frames --replay results/frame-observations.csv
	./build/frame_benchmark data build/calibrated-frames export 20270129
	python3 scripts/infer_frame_detections.py build/calibrated-frames --replay results/frame-calibration/frame-observations.csv
	cp results/frame-calibration/frame-observations.csv results/frame-calibration/frame-detector-provenance.json build/calibrated-frames/
	./build/frame_calibration data build/frames build/calibrated-frames
	python3 scripts/summarize_frame_calibration.py build/calibrated-frames build/calibrated-frames/frame-calibration-summary.json
	for kind in labels models cases factorial; do cmp results/frame-calibration/frame-calibration-$$kind.csv build/calibrated-frames/frame-calibration-$$kind.csv || exit 1; done
	cmp results/frame-calibration/frame-calibration-summary.json build/calibrated-frames/frame-calibration-summary.json

frame-calibration-data-sanitize: frame-calibration-replay
	$(CXX) $(CPPFLAGS) $(CXXFLAGS) -g -fsanitize=address,undefined -fno-omit-frame-pointer $(FRAME_CALIBRATION_SOURCES) -o build/frame_calibration_san
	./build/frame_calibration_san data build/frames build/calibrated-frames
	for kind in labels models cases factorial; do cmp results/frame-calibration/frame-calibration-$$kind.csv build/calibrated-frames/frame-calibration-$$kind.csv || exit 1; done

# Independent geographic transfer test; the five archived Apollo development
# passes remain the sole fitting data. Acquisition writes ignored files only.
HOLDOUT = build/geographic-holdout
HOLDOUT_SEED = 20270203
MODEL_PROJECT = ../lunar-crater-illumination
NUMPY_PYTHON ?= $(MODEL_PROJECT)/.venv/bin/python
.PHONY: geographic-acquire geographic-export geographic-evaluate geographic-replay
geographic-acquire:
	$(MODEL_PROJECT)/.venv/bin/python scripts/prepare_geographic_holdout.py $(MODEL_PROJECT) data $(HOLDOUT)/data

geographic-export: build/frame_benchmark
	./build/frame_benchmark $(HOLDOUT)/data $(HOLDOUT)/frames export $(HOLDOUT_SEED) --holdout

geographic-evaluate:
	./build/frame_benchmark $(HOLDOUT)/data $(HOLDOUT)/frames evaluate $(HOLDOUT_SEED) --holdout
	python3 scripts/summarize_frame_detector.py $(HOLDOUT)/frames $(HOLDOUT)/frames/frame-summary.json --holdout-manifest $(HOLDOUT)/data/manifest.tsv

.PHONY: geographic-restore
geographic-restore:
	python3 scripts/geographic_fixture.py restore $(HOLDOUT)/data results/geographic-holdout/fixture.zip results/geographic-holdout/fixture-sha256.json

geographic-replay:
	$(MAKE) HOLDOUT=build/geographic-replay geographic-restore geographic-export
	python3 scripts/infer_frame_detections.py build/geographic-replay/frames --replay results/geographic-holdout/frame-observations.csv --expected-count $$(($$(wc -l < build/geographic-replay/frames/frames.csv) - 1))
	cp results/geographic-holdout/frame-observations.csv results/geographic-holdout/frame-detector-provenance.json build/geographic-replay/frames/
	$(MAKE) HOLDOUT=build/geographic-replay geographic-evaluate
	cmp results/geographic-holdout/frame-cases.csv build/geographic-replay/frames/frame-cases.csv
	cmp results/geographic-holdout/frame-summary.json build/geographic-replay/frames/frame-summary.json

.PHONY: geographic-inspector
geographic-inspector:
	python3 scripts/build_pose_inspector.py $(HOLDOUT)/data $(HOLDOUT)/frames docs/pose-inspector-template.html $(HOLDOUT)/inspector.html --geographic

# This diagnostic needs numpy for image alignment. The three reference
# rasters are included, so the alignment and detector replay are offline.
.PHONY: geographic-alignment-replay
geographic-alignment-replay: geographic-replay
	$(NUMPY_PYTHON) scripts/audit_geographic_registration.py build/geographic-replay/data build/geographic-alignment-replay/data build/geographic-alignment-replay/alignment-audit.json --reference-cache results/geographic-alignment/reference
	cmp results/geographic-alignment/alignment-audit.json build/geographic-alignment-replay/alignment-audit.json
	mkdir -p build/geographic-alignment-replay/frames
	cp -R build/geographic-replay/frames/. build/geographic-alignment-replay/frames/
	$(MAKE) HOLDOUT=build/geographic-alignment-replay geographic-evaluate
	cmp results/geographic-alignment/frame-cases.csv build/geographic-alignment-replay/frames/frame-cases.csv
	cmp results/geographic-alignment/frame-summary.json build/geographic-alignment-replay/frames/frame-summary.json
	python3 scripts/compare_geographic_registration.py build/geographic-replay/frames/frame-cases.csv build/geographic-alignment-replay/frames/frame-cases.csv build/geographic-alignment-replay/paired-comparison.json
	cmp results/geographic-alignment/paired-comparison.json build/geographic-alignment-replay/paired-comparison.json

.PHONY: geographic-fresh-replay
geographic-fresh-replay: geographic-alignment-replay
	$(MAKE) HOLDOUT=build/geographic-fresh-replay geographic-restore
	$(MAKE) HOLDOUT=build/geographic-fresh-replay HOLDOUT_SEED=20270204 geographic-export
	python3 scripts/infer_frame_detections.py build/geographic-fresh-replay/frames --replay results/geographic-fresh/frame-observations.csv --expected-count $$(($$(wc -l < build/geographic-fresh-replay/frames/frames.csv) - 1))
	cp results/geographic-fresh/frame-observations.csv results/geographic-fresh/frame-detector-provenance.json build/geographic-fresh-replay/frames/
	$(MAKE) HOLDOUT=build/geographic-fresh-replay HOLDOUT_SEED=20270204 geographic-evaluate
	mkdir -p build/geographic-fresh-aligned-replay/frames
	cp -R build/geographic-alignment-replay/data/. build/geographic-fresh-aligned-replay/data/
	cp -R build/geographic-fresh-replay/frames/. build/geographic-fresh-aligned-replay/frames/
	$(MAKE) HOLDOUT=build/geographic-fresh-aligned-replay HOLDOUT_SEED=20270204 geographic-evaluate
	cmp results/geographic-fresh/nominal/frame-cases.csv build/geographic-fresh-replay/frames/frame-cases.csv
	cmp results/geographic-fresh/nominal/frame-summary.json build/geographic-fresh-replay/frames/frame-summary.json
	cmp results/geographic-fresh/aligned/frame-cases.csv build/geographic-fresh-aligned-replay/frames/frame-cases.csv
	cmp results/geographic-fresh/aligned/frame-summary.json build/geographic-fresh-aligned-replay/frames/frame-summary.json
	python3 scripts/compare_geographic_registration.py build/geographic-fresh-replay/frames/frame-cases.csv build/geographic-fresh-aligned-replay/frames/frame-cases.csv build/geographic-fresh-replay/paired-comparison.json
	cmp results/geographic-fresh/paired-comparison.json build/geographic-fresh-replay/paired-comparison.json

FUSION_SOURCES = $(CRATER_POSE_COMMON) src/pgm.cpp src/repeat_data.cpp src/synthetic.cpp src/fusion.cpp src/confidence.cpp src/fusion_benchmark.cpp
FUSION_DEPS = $(CRATER_POSE_DEPS) src/frame_case_io.hpp src/repeat_calibration.hpp include/lunar/fusion.hpp include/lunar/confidence.hpp src/confidence_model_io.hpp src/frame_fusion.hpp
.PHONY: fusion-evaluate fusion-test fusion-sanitize
all: build/fusion_benchmark
check: build/fusion_benchmark
build/fusion_benchmark: $(FUSION_SOURCES) $(FUSION_DEPS) | build
	$(CXX) $(CPPFLAGS) $(CXXFLAGS) $(FUSION_SOURCES) -o $@

fusion-evaluate: build/fusion_benchmark
	./build/fusion_benchmark build/geographic-alignment-replay/data build/image-crater-fusion

build/fusion_test: src/fusion.cpp tests/fusion_test.cpp include/lunar/fusion.hpp $(CRATER_POSE_DEPS) | build
	$(CXX) $(CPPFLAGS) $(CXXFLAGS) src/fusion.cpp tests/fusion_test.cpp -o $@

fusion-test: build/fusion_test
	./build/fusion_test

fusion-sanitize: | build
	$(CXX) $(CPPFLAGS) $(CXXFLAGS) -g -fsanitize=address,undefined -fno-omit-frame-pointer src/fusion.cpp tests/fusion_test.cpp -o build/fusion_test_san
	./build/fusion_test_san

test: fusion-test
sanitize: fusion-sanitize

# Reproduce the frozen new-pose study from recorded detector observations.
.PHONY: fusion-replay fusion-data-sanitize
fusion-replay: geographic-alignment-replay build/fusion_benchmark
	./build/frame_benchmark build/geographic-alignment-replay/data build/image-crater-fusion-replay export 20270205 --holdout
	python3 scripts/infer_frame_detections.py build/image-crater-fusion-replay --replay results/image-crater-fusion/frame-observations.csv --expected-count 24
	./build/fusion_benchmark build/geographic-alignment-replay/data build/image-crater-fusion-replay
	python3 scripts/summarize_fusion.py build/image-crater-fusion-replay/fusion-cases.csv build/image-crater-fusion-replay/fusion-summary.json
	cmp results/image-crater-fusion/fusion-cases.csv build/image-crater-fusion-replay/fusion-cases.csv
	cmp results/image-crater-fusion/fusion-summary.json build/image-crater-fusion-replay/fusion-summary.json

fusion-data-sanitize: fusion-replay
	$(CXX) $(CPPFLAGS) $(CXXFLAGS) -g -fsanitize=address,undefined -fno-omit-frame-pointer $(FUSION_SOURCES) -o build/fusion_benchmark_san
	./build/fusion_benchmark_san build/geographic-alignment-replay/data build/image-crater-fusion-replay
	cmp results/image-crater-fusion/fusion-cases.csv build/image-crater-fusion-replay/fusion-cases.csv

.PHONY: camera-stress-test camera-stress-replay camera-stress-sanitize
camera-stress-test:
	python3 scripts/test_degrade_camera_frames.py

test: camera-stress-test

camera-stress-replay: fusion-replay
	python3 scripts/degrade_camera_frames.py build/image-crater-fusion-replay build/fusion-camera-stress-replay --verify-provenance results/fusion-camera-stress
	for condition in noise occlusion; do \
	  python3 scripts/infer_frame_detections.py build/fusion-camera-stress-replay/$$condition --replay results/fusion-camera-stress/$$condition/frame-observations.csv --expected-count 24 && \
	  ./build/fusion_benchmark build/geographic-alignment-replay/data build/fusion-camera-stress-replay/$$condition $$condition && \
	  cmp results/fusion-camera-stress/$$condition/fusion-cases.csv build/fusion-camera-stress-replay/$$condition/fusion-cases.csv || exit 1; \
	done
	python3 scripts/summarize_fusion_stress.py results/image-crater-fusion/fusion-cases.csv build/fusion-camera-stress-replay build/fusion-camera-stress-replay/stress-summary.json
	cmp results/fusion-camera-stress/stress-summary.json build/fusion-camera-stress-replay/stress-summary.json

camera-stress-sanitize: camera-stress-replay
	$(CXX) $(CPPFLAGS) $(CXXFLAGS) -g -fsanitize=address,undefined -fno-omit-frame-pointer $(FUSION_SOURCES) -o build/fusion_benchmark_san
	for condition in noise occlusion; do \
	  ./build/fusion_benchmark_san build/geographic-alignment-replay/data build/fusion-camera-stress-replay/$$condition $$condition && \
	  cmp results/fusion-camera-stress/$$condition/fusion-cases.csv build/fusion-camera-stress-replay/$$condition/fusion-cases.csv || exit 1; \
	done

# Frozen external test: two March 17 tiles, selected before navigation.
.PHONY: second-geographic-replay second-geographic-sanitize
second-geographic-replay: build/frame_benchmark build/fusion_benchmark
	$(NUMPY_PYTHON) scripts/restore_second_geography.py results/second-geographic-holdout build/second-geographic-replay
	./build/frame_benchmark build/second-geographic-replay/aligned build/second-geographic-replay/frames export 20270207 --holdout
	python3 scripts/replay_visibility_study.py build/second-geographic-replay/frames results/second-geographic-holdout --single-count 16
	./build/fusion_benchmark build/second-geographic-replay/aligned build/second-geographic-replay/frames --seed 20270207 --tiles 2
	python3 scripts/summarize_second_geography.py build/second-geographic-replay/aligned build/second-geographic-replay/frames/fusion-cases.csv build/second-geographic-replay/fusion-summary.json
	cmp results/second-geographic-holdout/fusion-cases.csv build/second-geographic-replay/frames/fusion-cases.csv
	cmp results/second-geographic-holdout/fusion-summary.json build/second-geographic-replay/fusion-summary.json

second-geographic-sanitize: second-geographic-replay
	$(CXX) $(CPPFLAGS) $(CXXFLAGS) -g -fsanitize=address,undefined -fno-omit-frame-pointer $(FUSION_SOURCES) -o build/fusion_second_geography_san
	./build/fusion_second_geography_san build/second-geographic-replay/aligned build/second-geographic-replay/frames --seed 20270207 --tiles 2
	cmp results/second-geographic-holdout/fusion-cases.csv build/second-geographic-replay/frames/fusion-cases.csv

# Fresh matched clean/noisy/occluded frames: original vs visibility-aware
# navigation and a separate visibility-adapted detector.
.PHONY: visibility-adapter-test visibility-replay visibility-sanitize
visibility-adapter-test:
	$(NUMPY_PYTHON) scripts/test_visibility_adapter.py

visibility-replay: geographic-alignment-replay build/fusion_benchmark
	./build/frame_benchmark build/geographic-alignment-replay/data build/visibility-study-replay/ordinary/original export 20270208 --holdout
	python3 scripts/replay_visibility_study.py build/visibility-study-replay results/visibility-aware-fusion
	for variant in ordinary visibility adapted; do for condition in original noise occlusion; do \
	  if [ "$$variant" = ordinary ]; then opts=""; else opts="--visible"; fi; \
	  ./build/fusion_benchmark build/geographic-alignment-replay/data build/visibility-study-replay/$$variant/$$condition $$condition --seed 20270208 $$opts && \
	  cmp results/visibility-aware-fusion/$$variant/$$condition/fusion-cases.csv build/visibility-study-replay/$$variant/$$condition/fusion-cases.csv || exit 1; \
	done; done
	python3 scripts/summarize_visibility.py build/visibility-study-replay build/visibility-study-replay/visibility-summary.json
	cmp results/visibility-aware-fusion/visibility-summary.json build/visibility-study-replay/visibility-summary.json

visibility-sanitize: visibility-replay
	$(CXX) $(CPPFLAGS) $(CXXFLAGS) -g -fsanitize=address,undefined -fno-omit-frame-pointer $(FUSION_SOURCES) -o build/fusion_visibility_san
	for variant in ordinary visibility adapted; do for condition in original noise occlusion; do \
	  if [ "$$variant" = ordinary ]; then opts=""; else opts="--visible"; fi; \
	  ./build/fusion_visibility_san build/geographic-alignment-replay/data build/visibility-study-replay/$$variant/$$condition $$condition --seed 20270208 $$opts && \
	  cmp results/visibility-aware-fusion/$$variant/$$condition/fusion-cases.csv build/visibility-study-replay/$$variant/$$condition/fusion-cases.csv || exit 1; \
	done; done

.PHONY: second-visibility-replay second-visibility-sanitize
second-visibility-replay: second-geographic-replay
	./build/frame_benchmark build/second-geographic-replay/aligned build/second-visibility-replay/ordinary/original export 20270207 --holdout
	python3 scripts/replay_visibility_study.py build/second-visibility-replay results/second-geographic-visibility --expected-count 16
	for variant in ordinary visibility adapted; do for condition in original noise occlusion; do \
	  if [ "$$variant" = ordinary ]; then opts=""; else opts="--visible"; fi; \
	  ./build/fusion_benchmark build/second-geographic-replay/aligned build/second-visibility-replay/$$variant/$$condition $$condition --seed 20270207 --tiles 2 $$opts && \
	  cmp results/second-geographic-visibility/$$variant/$$condition/fusion-cases.csv build/second-visibility-replay/$$variant/$$condition/fusion-cases.csv || exit 1; \
	done; done
	python3 scripts/summarize_visibility.py build/second-visibility-replay build/second-visibility-replay/visibility-summary.json --manifest build/second-geographic-replay/aligned/manifest.tsv
	cmp results/second-geographic-visibility/visibility-summary.json build/second-visibility-replay/visibility-summary.json

second-visibility-sanitize: second-visibility-replay
	$(CXX) $(CPPFLAGS) $(CXXFLAGS) -g -fsanitize=address,undefined -fno-omit-frame-pointer $(FUSION_SOURCES) -o build/fusion_second_visibility_san
	for variant in ordinary visibility adapted; do for condition in original noise occlusion; do \
	  if [ "$$variant" = ordinary ]; then opts=""; else opts="--visible"; fi; \
	  ./build/fusion_second_visibility_san build/second-geographic-replay/aligned build/second-visibility-replay/$$variant/$$condition $$condition --seed 20270207 --tiles 2 $$opts && \
	  cmp results/second-geographic-visibility/$$variant/$$condition/fusion-cases.csv build/second-visibility-replay/$$variant/$$condition/fusion-cases.csv || exit 1; \
	done; done

.PHONY: visibility-inspector
visibility-inspector: visibility-replay second-visibility-replay
	$(NUMPY_PYTHON) scripts/build_visibility_inspector.py docs/visibility-inspector-template.html build/visibility-inspector.html \
	  --study 'Highland and Reiner (fresh poses)' build/geographic-alignment-replay/data build/visibility-study-replay results/visibility-aware-fusion \
	  --study 'March Impact (new region)' build/second-geographic-replay/aligned build/second-visibility-replay results/second-geographic-visibility
	node scripts/test_visibility_inspector.mjs build/visibility-inspector.html

.PHONY: pose-confidence-replay pose-confidence-test
pose-confidence-test:
	python3 scripts/test_pose_confidence.py

pose-confidence-replay: pose-confidence-test | build
	python3 scripts/pose_confidence.py results build/pose-confidence-summary.json
	cmp results/pose-confidence/confidence-summary.json build/pose-confidence-summary.json

test: pose-confidence-test

.PHONY: spatial-test spatial-replay spatial-sanitize
spatial-test:
	python3 scripts/test_spatial_study.py
	python3 scripts/test_spatial_summary.py

test: spatial-test

# All experiments are replayable from the committed detector circles and
# checksum-verified map data; only the original detector run needs its model.
spatial-replay: geographic-alignment-replay second-geographic-replay spatial-test
	for study in highland_reiner march_impact; do \
	  if [ "$$study" = highland_reiner ]; then data=build/geographic-alignment-replay/data; count=24; tiles=3; else data=build/second-geographic-replay/aligned; count=16; tiles=2; fi; \
	  root=build/spatial-replay/$$study; recorded=results/spatial-visibility/$$study; \
	  ./build/frame_benchmark "$$data" "$$root/column/original" export 20270209 --holdout && \
	  python3 scripts/spatial_study.py "$$root" "$$count" --replay "$$recorded" || exit 1; \
	  for variant in column spatial adapted; do for condition in original interior double_noise; do \
	    if [ "$$variant" = column ]; then mode=--visible; else mode=--spatial; fi; \
	    ./build/fusion_benchmark "$$data" "$$root/$$variant/$$condition" "$$condition" --seed 20270209 --tiles "$$tiles" "$$mode" && \
	    cmp "$$recorded/$$variant/$$condition/fusion-cases.csv" "$$root/$$variant/$$condition/fusion-cases.csv" && \
	    cmp "$$recorded/$$variant/$$condition/visibility-counts.csv" "$$root/$$variant/$$condition/visibility-counts.csv" || exit 1; \
	    if [ "$$variant" != spatial ]; then cp "$$recorded/$$variant/$$condition/frame-detector-provenance.json" "$$root/$$variant/$$condition/"; fi; \
	  done; done; \
	done
	python3 scripts/summarize_spatial.py build/spatial-replay build/spatial-replay/spatial-summary.json
	cmp results/spatial-visibility/spatial-summary.json build/spatial-replay/spatial-summary.json

spatial-sanitize: spatial-replay
	$(CXX) $(CPPFLAGS) $(CXXFLAGS) -g -fsanitize=address,undefined -fno-omit-frame-pointer $(FUSION_SOURCES) -o build/fusion_spatial_san
	for study in highland_reiner march_impact; do \
	  if [ "$$study" = highland_reiner ]; then data=build/geographic-alignment-replay/data; tiles=3; else data=build/second-geographic-replay/aligned; tiles=2; fi; \
	  root=build/spatial-replay/$$study; recorded=results/spatial-visibility/$$study; \
	  for variant in column spatial adapted; do for condition in original interior double_noise; do \
	    if [ "$$variant" = column ]; then mode=--visible; else mode=--spatial; fi; \
	    ./build/fusion_spatial_san "$$data" "$$root/$$variant/$$condition" "$$condition" --seed 20270209 --tiles "$$tiles" "$$mode" && \
	    cmp "$$recorded/$$variant/$$condition/fusion-cases.csv" "$$root/$$variant/$$condition/fusion-cases.csv" && \
	    cmp "$$recorded/$$variant/$$condition/visibility-counts.csv" "$$root/$$variant/$$condition/visibility-counts.csv" || exit 1; \
	  done; done; \
	done

.PHONY: spatial-inspector
spatial-inspector: visibility-replay second-visibility-replay spatial-replay
	$(NUMPY_PYTHON) scripts/build_visibility_inspector.py docs/visibility-inspector-template.html build/spatial-inspector.html --confidence-summary results/calibrated-confidence/calibrated-confidence-summary.json \
	  --study 'Highland and Reiner (blank columns)' build/geographic-alignment-replay/data build/visibility-study-replay results/visibility-aware-fusion \
	  --study 'March Impact (blank columns)' build/second-geographic-replay/aligned build/second-visibility-replay results/second-geographic-visibility \
	  --spatial-study 'Highland and Reiner (spatial mask)' build/geographic-alignment-replay/data build/spatial-replay/highland_reiner results/spatial-visibility \
	  --spatial-study 'March Impact (spatial mask)' build/second-geographic-replay/aligned build/spatial-replay/march_impact results/spatial-visibility
	node scripts/test_visibility_inspector.mjs build/spatial-inspector.html

.PHONY: confidence-test confidence-sanitize calibrated-confidence-test
build/confidence_test: src/confidence.cpp tests/confidence_test.cpp include/lunar/confidence.hpp $(FUSION_DEPS) | build
	$(CXX) $(CPPFLAGS) $(CXXFLAGS) src/confidence.cpp tests/confidence_test.cpp -o $@
confidence-test: build/confidence_test
	./build/confidence_test
confidence-sanitize: | build
	$(CXX) $(CPPFLAGS) $(CXXFLAGS) -g -fsanitize=address,undefined -fno-omit-frame-pointer src/confidence.cpp tests/confidence_test.cpp -o build/confidence_test_san
	./build/confidence_test_san
calibrated-confidence-test:
	python3 scripts/test_calibrated_confidence.py
test: confidence-test calibrated-confidence-test
sanitize: confidence-sanitize

.PHONY: calibrated-confidence-replay calibrated-confidence-sanitize
calibrated-confidence-replay: visibility-replay second-visibility-replay spatial-replay calibrated-confidence-test
	python3 scripts/calibrated_confidence.py results build/calibrated-confidence-summary.json
	cmp results/calibrated-confidence/calibrated-confidence-summary.json build/calibrated-confidence-summary.json
	sh scripts/replay_confidence_navigation.sh

calibrated-confidence-sanitize: calibrated-confidence-replay
	$(CXX) $(CPPFLAGS) $(CXXFLAGS) -g -fsanitize=address,undefined -fno-omit-frame-pointer $(FUSION_SOURCES) -o build/fusion_confidence_san
	FUSION_BENCHMARK=./build/fusion_confidence_san sh scripts/replay_confidence_navigation.sh

# Sequential camera experiment with bounded motion-only fallback.
TRAJECTORY_SOURCES = $(filter-out src/fusion_benchmark.cpp,$(FUSION_SOURCES)) src/tracking.cpp src/trajectory_benchmark.cpp
TRAJECTORY_DEPS = $(FUSION_DEPS) include/lunar/tracking.hpp src/trajectory.hpp
build/trajectory_benchmark: $(TRAJECTORY_SOURCES) $(TRAJECTORY_DEPS) | build
	$(CXX) $(CPPFLAGS) $(CXXFLAGS) $(TRAJECTORY_SOURCES) -o $@
check: build/trajectory_benchmark

.PHONY: tracking-test tracking-sanitize
build/tracking_test: src/tracking.cpp src/synthetic.cpp tests/tracking_test.cpp $(TRAJECTORY_DEPS) | build
	$(CXX) $(CPPFLAGS) -Isrc $(CXXFLAGS) src/tracking.cpp src/synthetic.cpp src/scoring.cpp src/registration.cpp tests/tracking_test.cpp -o $@
tracking-test: build/tracking_test
	./build/tracking_test
tracking-sanitize: | build
	$(CXX) $(CPPFLAGS) -Isrc $(CXXFLAGS) -g -fsanitize=address,undefined -fno-omit-frame-pointer src/tracking.cpp src/synthetic.cpp src/scoring.cpp src/registration.cpp tests/tracking_test.cpp -o build/tracking_test_san
	./build/tracking_test_san
test: tracking-test
sanitize: tracking-sanitize

.PHONY: trajectory-test trajectory-replay trajectory-sanitize trajectory-inspector
trajectory-test:
	python3 scripts/test_trajectory.py
test: trajectory-test

trajectory-replay: geographic-alignment-replay second-geographic-replay build/trajectory_benchmark trajectory-test
	for study in highland_reiner march_impact; do \
	  if [ "$$study" = highland_reiner ]; then data=build/geographic-alignment-replay/data; seq=6; else data=build/second-geographic-replay/aligned; seq=4; fi; \
	  root=build/trajectory-replay/$$study; recorded=results/trajectory/$$study; \
	  ./build/trajectory_benchmark "$$data" "$$root/raw" export && \
	  python3 scripts/prepare_trajectory.py "$$root/raw" "$$root/frames" "$$seq" --replay "$$recorded" && \
	  ./build/trajectory_benchmark "$$data" "$$root/frames" evaluate results/calibrated-confidence/confidence-models.tsv && \
	  cmp "$$recorded/trajectory-cases.csv" "$$root/frames/trajectory-cases.csv" && \
	  cp "$$root/frames/trajectory-cases.csv" "$$root/trajectory-cases.csv" || exit 1; \
	done
	python3 scripts/summarize_trajectory.py build/trajectory-replay build/trajectory-replay/trajectory-summary.json
	cmp results/trajectory/trajectory-summary.json build/trajectory-replay/trajectory-summary.json

trajectory-sanitize: trajectory-replay
	$(CXX) $(CPPFLAGS) $(CXXFLAGS) -g -fsanitize=address,undefined -fno-omit-frame-pointer $(TRAJECTORY_SOURCES) -o build/trajectory_benchmark_san
	for study in highland_reiner march_impact; do \
	  if [ "$$study" = highland_reiner ]; then data=build/geographic-alignment-replay/data; else data=build/second-geographic-replay/aligned; fi; \
	  ./build/trajectory_benchmark_san "$$data" "build/trajectory-replay/$$study/frames" evaluate results/calibrated-confidence/confidence-models.tsv && \
	  cmp "results/trajectory/$$study/trajectory-cases.csv" "build/trajectory-replay/$$study/frames/trajectory-cases.csv" || exit 1; \
	done

trajectory-inspector: trajectory-replay
	python3 scripts/build_trajectory_inspector.py build/trajectory-replay build/geographic-alignment-replay/data build/second-geographic-replay/aligned docs/trajectory-inspector-template.html build/trajectory-inspector.html
	node scripts/test_trajectory_inspector.mjs build/trajectory-inspector.html
