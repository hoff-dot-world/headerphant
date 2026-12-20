CFLAGS = -std=gnu11 -Wall -Wextra -Wno-unused-parameter -pedantic -g -Idsa -Iutil -Inet
CXXSTD = -std=c++17
CXXFLAGS = $(CXXSTD) -Wall -Wextra -pedantic -g
BENCH_FLAGS = -O2 -Iperfo/c
GO = go

.PHONY: all test bench potholez

all: test potholez

test: test_arena test_bloom test_csv test_fifo test_filez test_hashmap test_linkedlist \
      test_pool test_socket test_stringz test_vector

bench:
	python3 perfo/bench.py $(BENCH_ARGS)

build:
	mkdir -p build

potholez: build/potholez
build/potholez: game/potholez.c util/arena.h util/filez.h util/stringz.h \
                dsa/fifo.h dsa/hashmap.h dsa/vector.h | build
	$(CC) $(CFLAGS) game/potholez.c -o build/potholez

list:
	@LC_ALL=C $(MAKE) -pRrq -f $(firstword $(MAKEFILE_LIST)) : 2>/dev/null | awk -v RS= -F: '/(^|\n)# Files(\n|$$)/,/(^|\n)# Finished Make data base/ {if ($$1 !~ "^[#.]") {print $$1}}' | sort | grep -E -v -e '^[^[:alnum:]]' -e '^$@$$'
# IMPORTANT: The line above must be indented by (at least one) 
#            *actual TAB character* - *spaces* do *not* work.

# Unit tests

test_arena: build/test_arena
build/test_arena: tests/test_arena.c util/arena.h | build
	$(CC) $(CFLAGS) tests/test_arena.c -o build/test_arena

test_bloom: build/test_bloom
build/test_bloom: tests/test_bloom.c dsa/bloom.h | build
	$(CC) $(CFLAGS) tests/test_bloom.c -o build/test_bloom -lm

test_csv: build/test_csv
build/test_csv: tests/test_csv.c util/csv.h util/filez.h util/stringz.h | build
	$(CC) $(CFLAGS) tests/test_csv.c -o build/test_csv

test_fifo: build/test_fifo
build/test_fifo: tests/test_fifo.c dsa/fifo.h | build
	$(CC) $(CFLAGS) tests/test_fifo.c -o build/test_fifo

test_filez: build/test_filez
build/test_filez: tests/test_filez.c util/filez.h util/stringz.h | build
	$(CC) $(CFLAGS) tests/test_filez.c -o build/test_filez

test_hashmap: build/test_hashmap
build/test_hashmap: tests/test_hashmap.c dsa/hashmap.h | build
	$(CC) $(CFLAGS) tests/test_hashmap.c -o build/test_hashmap

test_linkedlist: build/test_linkedlist
build/test_linkedlist: tests/test_linkedlist.c dsa/linkedlist.h dsa/fifo.h | build
	$(CC) $(CFLAGS) tests/test_linkedlist.c -o build/test_linkedlist

test_pool: build/test_pool
build/test_pool: tests/test_pool.c util/pool.h dsa/fifo.h | build
	$(CC) $(CFLAGS) tests/test_pool.c -o build/test_pool

test_socket: build/test_socket
build/test_socket: tests/test_socket.c net/socket.h | build
	$(CC) $(CFLAGS) tests/test_socket.c -o build/test_socket

test_stringz: build/test_stringz
build/test_stringz: tests/test_stringz.c util/stringz.h | build
	$(CC) $(CFLAGS) tests/test_stringz.c -o build/test_stringz

test_vector: build/test_vector
build/test_vector: tests/test_vector.c dsa/vector.h | build
	$(CC) $(CFLAGS) tests/test_vector.c -o build/test_vector

# C benchmarks

build/bench_main.o: perfo/c/bench_main_linux.c perfo/c/bench.h | build
	$(CC) $(CFLAGS) $(BENCH_FLAGS) -c perfo/c/bench_main_linux.c -o build/bench_main.o

build/bench_arena: perfo/c/bench_arena.c util/arena.h build/bench_main.o
	$(CC) $(CFLAGS) $(BENCH_FLAGS) perfo/c/bench_arena.c build/bench_main.o -o build/bench_arena

build/bench_csv: perfo/c/bench_csv.c util/csv.h util/filez.h util/stringz.h build/bench_main.o
	$(CC) $(CFLAGS) $(BENCH_FLAGS) perfo/c/bench_csv.c build/bench_main.o -o build/bench_csv

build/bench_fifo: perfo/c/bench_fifo.c dsa/fifo.h build/bench_main.o
	$(CC) $(CFLAGS) $(BENCH_FLAGS) perfo/c/bench_fifo.c build/bench_main.o -o build/bench_fifo

build/bench_filez: perfo/c/bench_filez.c util/filez.h util/stringz.h build/bench_main.o
	$(CC) $(CFLAGS) $(BENCH_FLAGS) perfo/c/bench_filez.c build/bench_main.o -o build/bench_filez

build/bench_hashmap: perfo/c/bench_hashmap.c dsa/hashmap.h util/stringz.h build/bench_main.o
	$(CC) $(CFLAGS) $(BENCH_FLAGS) perfo/c/bench_hashmap.c build/bench_main.o -o build/bench_hashmap

build/bench_linkedlist: perfo/c/bench_linkedlist.c dsa/linkedlist.h dsa/fifo.h build/bench_main.o
	$(CC) $(CFLAGS) $(BENCH_FLAGS) perfo/c/bench_linkedlist.c build/bench_main.o -o build/bench_linkedlist

build/bench_pool: perfo/c/bench_pool.c util/pool.h dsa/fifo.h build/bench_main.o
	$(CC) $(CFLAGS) $(BENCH_FLAGS) perfo/c/bench_pool.c build/bench_main.o -o build/bench_pool

build/bench_socket: perfo/c/bench_socket.c net/socket.h build/bench_main.o
	$(CC) $(CFLAGS) $(BENCH_FLAGS) perfo/c/bench_socket.c build/bench_main.o -o build/bench_socket

build/bench_stringz: perfo/c/bench_stringz.c util/stringz.h build/bench_main.o
	$(CC) $(CFLAGS) $(BENCH_FLAGS) perfo/c/bench_stringz.c build/bench_main.o -o build/bench_stringz

build/bench_vector: perfo/c/bench_vector.c dsa/vector.h build/bench_main.o
	$(CC) $(CFLAGS) $(BENCH_FLAGS) perfo/c/bench_vector.c build/bench_main.o -o build/bench_vector

# C++ benchmarks

build/bench_arena_cpp: perfo/cpp/bench_arena.cpp build/bench_main.o
	$(CXX) $(CXXFLAGS) $(BENCH_FLAGS) perfo/cpp/bench_arena.cpp build/bench_main.o -o build/bench_arena_cpp

build/bench_fifo_cpp: perfo/cpp/bench_fifo.cpp build/bench_main.o
	$(CXX) $(CXXFLAGS) $(BENCH_FLAGS) perfo/cpp/bench_fifo.cpp build/bench_main.o -o build/bench_fifo_cpp

build/bench_filez_cpp: perfo/cpp/bench_filez.cpp build/bench_main.o
	$(CXX) $(CXXFLAGS) $(BENCH_FLAGS) perfo/cpp/bench_filez.cpp build/bench_main.o -o build/bench_filez_cpp

build/bench_hashmap_cpp: perfo/cpp/bench_hashmap.cpp build/bench_main.o
	$(CXX) $(CXXFLAGS) $(BENCH_FLAGS) perfo/cpp/bench_hashmap.cpp build/bench_main.o -o build/bench_hashmap_cpp

build/bench_linkedlist_cpp: perfo/cpp/bench_linkedlist.cpp build/bench_main.o
	$(CXX) $(CXXFLAGS) $(BENCH_FLAGS) perfo/cpp/bench_linkedlist.cpp build/bench_main.o -o build/bench_linkedlist_cpp

build/bench_pool_cpp: perfo/cpp/bench_pool.cpp build/bench_main.o
	$(CXX) $(CXXFLAGS) $(BENCH_FLAGS) perfo/cpp/bench_pool.cpp build/bench_main.o -o build/bench_pool_cpp

build/bench_stringz_cpp: private CXXSTD = -std=c++23
build/bench_stringz_cpp: perfo/cpp/bench_stringz.cpp build/bench_main.o
	$(CXX) $(CXXFLAGS) $(BENCH_FLAGS) perfo/cpp/bench_stringz.cpp build/bench_main.o -o build/bench_stringz_cpp

build/bench_vector_cpp: perfo/cpp/bench_vector.cpp build/bench_main.o
	$(CXX) $(CXXFLAGS) $(BENCH_FLAGS) perfo/cpp/bench_vector.cpp build/bench_main.o -o build/bench_vector_cpp

# Go benchmarks

build/bench_csv_go: go.mod perfo/go/internal/bench/bench.go perfo/go/internal/bench/clock_linux.go perfo/go/csv/bench_csv.go | build
	$(GO) build -o build/bench_csv_go ./perfo/go/csv

build/bench_fifo_go: go.mod perfo/go/internal/bench/bench.go perfo/go/internal/bench/clock_linux.go perfo/go/fifo/bench_fifo.go | build
	$(GO) build -o build/bench_fifo_go ./perfo/go/fifo

build/bench_filez_go: go.mod perfo/go/internal/bench/bench.go perfo/go/internal/bench/clock_linux.go perfo/go/filez/bench_filez.go | build
	$(GO) build -o build/bench_filez_go ./perfo/go/filez

build/bench_hashmap_go: go.mod perfo/go/internal/bench/bench.go perfo/go/internal/bench/clock_linux.go perfo/go/hashmap/bench_hashmap.go | build
	$(GO) build -o build/bench_hashmap_go ./perfo/go/hashmap

build/bench_linkedlist_go: go.mod perfo/go/internal/bench/bench.go perfo/go/internal/bench/clock_linux.go perfo/go/linkedlist/bench_linkedlist.go | build
	$(GO) build -o build/bench_linkedlist_go ./perfo/go/linkedlist

build/bench_pool_go: go.mod perfo/go/internal/bench/bench.go perfo/go/internal/bench/clock_linux.go perfo/go/pool/bench_pool.go | build
	$(GO) build -o build/bench_pool_go ./perfo/go/pool

build/bench_socket_go: go.mod perfo/go/internal/bench/bench.go perfo/go/internal/bench/clock_linux.go perfo/go/socket/bench_socket.go | build
	$(GO) build -o build/bench_socket_go ./perfo/go/socket

build/bench_stringz_go: go.mod perfo/go/internal/bench/bench.go perfo/go/internal/bench/clock_linux.go perfo/go/stringz/bench_stringz.go | build
	$(GO) build -o build/bench_stringz_go ./perfo/go/stringz

build/bench_vector_go: go.mod perfo/go/internal/bench/bench.go perfo/go/internal/bench/clock_linux.go perfo/go/vector/bench_vector.go | build
	$(GO) build -o build/bench_vector_go ./perfo/go/vector
