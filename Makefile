CFLAGS = -std=gnu11 -Wall -Wextra -Wno-unused-parameter -pedantic -g -Idsa -Iutil -Inet -Ithread
CXXSTD = -std=c++17
CXXFLAGS = $(CXXSTD) -Wall -Wextra -pedantic -g
BENCH_FLAGS = -O2 -Iperfo/c -MMD -MP
GO = go

.PHONY: all test bench potholez

all: test potholez

test: test_arena test_bloom test_csv test_fifo test_filez test_hashmap test_linkedlist \
      test_platform test_pool test_socket test_stringz test_vector \
      test_thread test_mutex test_condvar test_mpmcqueue test_waitgroup test_threadpool

bench:
	python3 perfo/bench.py $(BENCH_ARGS)

build:
	mkdir -p build

potholez: build/potholez
build/potholez: game/potholez.c util/arena.h util/filez.h util/stringz.h \
                dsa/fifo.h dsa/hashmap.h dsa/vector.h | build
	$(CC) $(CFLAGS) game/potholez.c -o build/potholez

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

test_platform: build/test_platform
build/test_platform: tests/test_platform.c util/platform.h | build
	$(CC) $(CFLAGS) tests/test_platform.c -o build/test_platform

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

# thread/
test_thread: build/test_thread
build/test_thread: tests/test_thread.c thread/thread.h util/platform.h | build
	$(CC) $(CFLAGS) tests/test_thread.c -o build/test_thread -pthread

test_mutex: build/test_mutex
build/test_mutex: tests/test_mutex.c thread/mutex.h thread/thread.h util/platform.h | build
	$(CC) $(CFLAGS) tests/test_mutex.c -o build/test_mutex -pthread

test_condvar: build/test_condvar
build/test_condvar: tests/test_condvar.c thread/condvar.h thread/mutex.h thread/thread.h util/platform.h | build
	$(CC) $(CFLAGS) tests/test_condvar.c -o build/test_condvar -pthread

test_mpmcqueue: build/test_mpmcqueue
build/test_mpmcqueue: tests/test_mpmcqueue.c thread/mpmcqueue.h thread/condvar.h thread/mutex.h thread/thread.h dsa/fifo.h util/platform.h | build
	$(CC) $(CFLAGS) tests/test_mpmcqueue.c -o build/test_mpmcqueue -pthread

test_waitgroup: build/test_waitgroup
build/test_waitgroup: tests/test_waitgroup.c thread/waitgroup.h thread/condvar.h thread/mutex.h util/platform.h thread/thread.h | build
	$(CC) $(CFLAGS) tests/test_waitgroup.c -o build/test_waitgroup -pthread

test_threadpool: build/test_threadpool
build/test_threadpool: tests/test_threadpool.c thread/threadpool.h thread/mpmcqueue.h thread/condvar.h thread/mutex.h thread/thread.h dsa/fifo.h util/platform.h thread/waitgroup.h | build
	$(CC) $(CFLAGS) tests/test_threadpool.c -o build/test_threadpool -pthread

# C benchmarks

-include $(wildcard build/bench_*.d)

build/bench_main.o: perfo/c/bench_main_linux.c perfo/c/bench.h Makefile | build
	$(CC) $(CFLAGS) $(BENCH_FLAGS) -c perfo/c/bench_main_linux.c -o build/bench_main.o

build/bench_arena: perfo/c/bench_arena.c util/arena.h build/bench_main.o
	$(CC) $(CFLAGS) $(BENCH_FLAGS) perfo/c/bench_arena.c build/bench_main.o -o build/bench_arena

build/bench_csv: perfo/c/bench_csv.c util/csv.h build/bench_main.o
	$(CC) $(CFLAGS) $(BENCH_FLAGS) perfo/c/bench_csv.c build/bench_main.o -o build/bench_csv

build/bench_fifo: perfo/c/bench_fifo.c dsa/fifo.h build/bench_main.o
	$(CC) $(CFLAGS) $(BENCH_FLAGS) perfo/c/bench_fifo.c build/bench_main.o -o build/bench_fifo

build/bench_filez: perfo/c/bench_filez.c util/filez.h build/bench_main.o
	$(CC) $(CFLAGS) $(BENCH_FLAGS) perfo/c/bench_filez.c build/bench_main.o -o build/bench_filez

build/bench_hashmap: perfo/c/bench_hashmap.c dsa/hashmap.h build/bench_main.o
	$(CC) $(CFLAGS) $(BENCH_FLAGS) perfo/c/bench_hashmap.c build/bench_main.o -o build/bench_hashmap

build/bench_linkedlist: perfo/c/bench_linkedlist.c dsa/linkedlist.h build/bench_main.o
	$(CC) $(CFLAGS) $(BENCH_FLAGS) perfo/c/bench_linkedlist.c build/bench_main.o -o build/bench_linkedlist

build/bench_pool: perfo/c/bench_pool.c util/pool.h build/bench_main.o
	$(CC) $(CFLAGS) $(BENCH_FLAGS) perfo/c/bench_pool.c build/bench_main.o -o build/bench_pool

build/bench_socket: perfo/c/bench_socket.c net/socket.h build/bench_main.o
	$(CC) $(CFLAGS) $(BENCH_FLAGS) perfo/c/bench_socket.c build/bench_main.o -o build/bench_socket

build/bench_stringz: perfo/c/bench_stringz.c util/stringz.h build/bench_main.o
	$(CC) $(CFLAGS) $(BENCH_FLAGS) perfo/c/bench_stringz.c build/bench_main.o -o build/bench_stringz

build/bench_vector: perfo/c/bench_vector.c dsa/vector.h build/bench_main.o
	$(CC) $(CFLAGS) $(BENCH_FLAGS) perfo/c/bench_vector.c build/bench_main.o -o build/bench_vector

# thread/
build/bench_thread: perfo/c/bench_thread.c thread/thread.h build/bench_main.o
	$(CC) $(CFLAGS) $(BENCH_FLAGS) perfo/c/bench_thread.c build/bench_main.o -o build/bench_thread -pthread

build/bench_mutex: perfo/c/bench_mutex.c thread/mutex.h build/bench_main.o
	$(CC) $(CFLAGS) $(BENCH_FLAGS) perfo/c/bench_mutex.c build/bench_main.o -o build/bench_mutex -pthread

build/bench_condvar: perfo/c/bench_condvar.c thread/condvar.h thread/mutex.h thread/thread.h build/bench_main.o
	$(CC) $(CFLAGS) $(BENCH_FLAGS) perfo/c/bench_condvar.c build/bench_main.o -o build/bench_condvar -pthread

build/bench_mpmcqueue: perfo/c/bench_mpmcqueue.c thread/mpmcqueue.h thread/thread.h build/bench_main.o
	$(CC) $(CFLAGS) $(BENCH_FLAGS) perfo/c/bench_mpmcqueue.c build/bench_main.o -o build/bench_mpmcqueue -pthread

build/bench_waitgroup: perfo/c/bench_waitgroup.c thread/waitgroup.h build/bench_main.o
	$(CC) $(CFLAGS) $(BENCH_FLAGS) perfo/c/bench_waitgroup.c build/bench_main.o -o build/bench_waitgroup -pthread

build/bench_threadpool: perfo/c/bench_threadpool.c thread/threadpool.h thread/waitgroup.h build/bench_main.o
	$(CC) $(CFLAGS) $(BENCH_FLAGS) perfo/c/bench_threadpool.c build/bench_main.o -o build/bench_threadpool -pthread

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

# thread/
build/bench_thread_cpp: perfo/cpp/bench_thread.cpp build/bench_main.o
	$(CXX) $(CXXFLAGS) $(BENCH_FLAGS) perfo/cpp/bench_thread.cpp build/bench_main.o -o build/bench_thread_cpp -pthread

build/bench_mutex_cpp: perfo/cpp/bench_mutex.cpp build/bench_main.o
	$(CXX) $(CXXFLAGS) $(BENCH_FLAGS) perfo/cpp/bench_mutex.cpp build/bench_main.o -o build/bench_mutex_cpp -pthread

build/bench_condvar_cpp: perfo/cpp/bench_condvar.cpp build/bench_main.o
	$(CXX) $(CXXFLAGS) $(BENCH_FLAGS) perfo/cpp/bench_condvar.cpp build/bench_main.o -o build/bench_condvar_cpp -pthread

build/bench_mpmcqueue_cpp: perfo/cpp/bench_mpmcqueue.cpp build/bench_main.o
	$(CXX) $(CXXFLAGS) $(BENCH_FLAGS) perfo/cpp/bench_mpmcqueue.cpp build/bench_main.o -o build/bench_mpmcqueue_cpp -pthread

build/bench_threadpool_cpp: perfo/cpp/bench_threadpool.cpp build/bench_main.o
	$(CXX) $(CXXFLAGS) $(BENCH_FLAGS) perfo/cpp/bench_threadpool.cpp build/bench_main.o -o build/bench_threadpool_cpp -pthread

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

# thread/
build/bench_mpmcqueue_go: go.mod perfo/go/internal/bench/bench.go perfo/go/internal/bench/clock_linux.go perfo/go/mpmcqueue/bench_mpmcqueue.go | build
	$(GO) build -o build/bench_mpmcqueue_go ./perfo/go/mpmcqueue

build/bench_waitgroup_go: go.mod perfo/go/internal/bench/bench.go perfo/go/internal/bench/clock_linux.go perfo/go/waitgroup/bench_waitgroup.go | build
	$(GO) build -o build/bench_waitgroup_go ./perfo/go/waitgroup
