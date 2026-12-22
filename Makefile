CXX = clang++
CPPFLAGS = -Iinclude
CXXFLAGS = -std=c++20 -O2 -Wall -Wextra -Wpedantic -Wconversion -Wshadow -Werror
CORE = src/scoring.cpp include/lunar/scoring.hpp

.PHONY: all test sanitize experiment check clean
all: build/experiment build/scoring_test

build:
	mkdir -p build

build/experiment: src/experiment.cpp $(CORE) | build
	$(CXX) $(CPPFLAGS) $(CXXFLAGS) src/scoring.cpp src/experiment.cpp -o $@

build/scoring_test: tests/scoring_test.cpp $(CORE) | build
	$(CXX) $(CPPFLAGS) $(CXXFLAGS) src/scoring.cpp tests/scoring_test.cpp -o $@

test: build/scoring_test
	./build/scoring_test

sanitize: | build
	$(CXX) $(CPPFLAGS) $(CXXFLAGS) -g -fsanitize=address,undefined -fno-omit-frame-pointer src/scoring.cpp tests/scoring_test.cpp -o build/scoring_test_san
	./build/scoring_test_san
	$(CXX) $(CPPFLAGS) $(CXXFLAGS) -g -fsanitize=address,undefined -fno-omit-frame-pointer src/scoring.cpp src/experiment.cpp -o build/experiment_san
	./build/experiment_san > /dev/null

experiment: build/experiment
	./build/experiment > build/results.json
	{ printf 'window.EXPERIMENT_RESULTS = '; cat build/results.json; printf ';\n'; } > build/results.js
	cat build/results.json

check: test sanitize experiment

clean:
	rm -rf build

REGISTRATION = src/registration.cpp src/pgm.cpp include/lunar/registration.hpp include/lunar/pgm.hpp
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
RANK_SOURCES = src/scoring.cpp src/registration.cpp src/pgm.cpp src/repeat_data.cpp src/landmarks.cpp src/rank_repeat.cpp
.PHONY: landmark-test landmark-sanitize rank-repeat
all: build/rank_repeat build/landmarks_test
build/landmarks_test: tests/landmarks_test.cpp $(LANDMARKS) $(CORE) | build
	$(CXX) $(CPPFLAGS) $(CXXFLAGS) src/scoring.cpp src/landmarks.cpp tests/landmarks_test.cpp -o $@

build/rank_repeat: $(RANK_SOURCES) $(CORE) $(REGISTRATION) $(REPEAT_DATA) $(LANDMARKS) | build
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
