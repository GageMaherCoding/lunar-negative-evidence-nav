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

build/rank_repeat: $(RANK_SOURCES) $(CORE) $(REGISTRATION) $(REPEAT_DATA) $(LANDMARKS) $(RELIABILITY) | build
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

POSE = src/pose.cpp include/lunar/pose.hpp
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
