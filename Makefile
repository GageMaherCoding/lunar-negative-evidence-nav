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
