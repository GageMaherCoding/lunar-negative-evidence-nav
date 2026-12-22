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
