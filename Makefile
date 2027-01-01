CXX ?= g++
CXXFLAGS ?= -std=c++17 -O2 -Wall -Wextra -Iinclude

all: cache-sim test_cache

cache-sim: src/main.cpp src/cache.cpp src/hierarchy.cpp include/cache.h include/hierarchy.h
	$(CXX) $(CXXFLAGS) src/main.cpp src/cache.cpp src/hierarchy.cpp -o $@

test_cache: tests/test_cache.cpp src/cache.cpp src/hierarchy.cpp include/cache.h include/hierarchy.h
	$(CXX) $(CXXFLAGS) tests/test_cache.cpp src/cache.cpp src/hierarchy.cpp -o $@

test: test_cache
	./test_cache

traces:
	python3 scripts/gen_trace.py sequential traces/sequential.trace
	python3 scripts/gen_trace.py loop traces/loop.trace
	python3 scripts/gen_trace.py matmul traces/matmul.trace
	python3 scripts/gen_trace.py random traces/random.trace

clean:
	rm -f cache-sim test_cache
.PHONY: all test traces clean
