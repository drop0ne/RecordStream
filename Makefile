CC ?= cc
CXX ?= c++
PYTHON ?= python3
CFLAGS ?= -O2
CXXFLAGS ?= -O2
WARN = -Wall -Wextra -Wpedantic -Wconversion -Werror
BINS = build/recordstream-c build/recordstream-cpp
APIS = build/test-c build/test-cpp

.PHONY: all test clean bench
all: $(BINS)
build:
	mkdir -p build

build/recordstream-c: c/recordstream.c c/recordstream.h c/main.c cli/driver.h | build
	$(CC) $(CPPFLAGS) $(CFLAGS) $(WARN) -std=c11 c/recordstream.c c/main.c $(LDFLAGS) -o $@

build/recordstream-cpp: cpp/recordstream.hpp cpp/main.cpp cli/driver.h | build
	$(CXX) $(CPPFLAGS) $(CXXFLAGS) $(WARN) -std=c++17 cpp/main.cpp $(LDFLAGS) -o $@

build/test-c: tests/test.c c/recordstream.c c/recordstream.h | build
	$(CC) $(CPPFLAGS) $(CFLAGS) $(WARN) -std=c11 c/recordstream.c tests/test.c $(LDFLAGS) -o $@

build/test-cpp: tests/test.cpp cpp/recordstream.hpp | build
	$(CXX) $(CPPFLAGS) $(CXXFLAGS) $(WARN) -std=c++17 tests/test.cpp $(LDFLAGS) -o $@

test: all $(APIS)
	./build/test-c
	./build/test-cpp
	$(PYTHON) tests/test.py

bench: all
	$(PYTHON) tests/bench.py

clean:
	$(RM) $(BINS) $(APIS)
