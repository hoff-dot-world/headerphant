# Cross-language benchmarks

I've benchmarked my headers against their equivalents in C++, Go and Python. You can run the same benchmarks on your own headers and compare your results with [mine](../README.md#benchmark-results).

Run `make bench` from the root of the repository to benchmark everything. You'll need 64-bit Linux, GNU Make, Python 3.9+, GNU C11, Go 1.21+ and C++17 (C++23 ranges for `stringz`).

If you've only completed a couple of headers you can pick and choose what gets built and run:

```sh
make bench BENCH_ARGS="--list"
make bench BENCH_ARGS="--header hashmap --operation get-hit --operation get-miss"
make bench BENCH_ARGS="--header fifo --operation push-growing --language go"
make bench BENCH_ARGS="--header vector --language c --count 262144 --rounds 16 --samples 7"
```

You can specify `--header`, `--operation` or `--language` (`c`, `cpp`, `go`, `python`) multiple times. C is always included in the comparisons. `--list` shows you what's available without compiling anything.

The default is five samples of four rounds each, where a round is 16,384 operations (256 for sockets, 1,024 for threads). If you change `--count` make sure it's a positive power of two.

Each percentage uses the median time per operation: `(C time - other time) / other time * 100`. As an example, `-25%` under Go means your implementation took 25% less time than Go's. A dash means the comparison either wasn't available or you filtered it out.

## Timing

Setup, validation and cleanup happen outside the timed loop. For example, the FIFO benchmark fills the queue before timing `pop` and checks the order of the items afterwards. The `err` check does belong inside the loop though, since the next call could overwrite it. Any allocations or garbage collection during the operation count too.

A monotonic clock times each batch. Divide the total nanoseconds by `count * rounds` and you get ns/op. Generally a batch is a whole round, capped at 256 operations for string `concat`, `split`, `join` and CSV `parse`, 64 for linked lists and pools and 16 for sockets.

Each operation gets `max(4, rounds)` warmup rounds and an extra round just before each sample to minimise the effect of page faults from the previous test. Neither counts towards your result.

You can choose a CPU with `taskset` if you like, e.g. `taskset -c 6 make bench` for CPU 6. Go runs with `GOMAXPROCS=1` and the C and C++ benchmarks compile with `-O2`.

### Running workers directly

Once you've built the benchmarks you can run them individually. The arguments are operation, count, rounds and capacity, e.g. for two rounds of 128 FIFO pops:

```sh
build/bench_fifo pop 128 2 128
build/bench_fifo_cpp pop 128 2 128
build/bench_fifo_go pop 128 2 128
python3 -B -m perfo.python.bench_fifo pop 128 2 128
```

You get back the elapsed nanoseconds, checksum and machine word size in bytes. `make bench` uses `--batch` to send multiple requests to the same process, one per line. This adds the batch count and minor and major page fault counts to the output. The runner checks the checksum, word size and batch count.

## Allocation rules

I've tried to match the inputs, initial capacity and memory ownership across the different languages. For example, all the vectors start with the same capacity but how you grow yours is entirely up to you.

For individual containers, both the `struct` and the underlying data live on the heap. In Go, `//go:noinline` on the constructors keeps the slice headers off the stack. The vector and FIFO benchmarks write to the reserved memory up front so the first append doesn't have to map those pages.

Some comparisons are missing because the other language's API doesn't allow the same setup. If you notice anything wrong with any of the ports please let me know :)

## Workloads

| Header | Other implementations | Operations |
| --- | --- | --- |
| `vector` | C++ `vector`, Go slice, Python `list` | `append`, `append-growing`, `get`, `set`, `pop` |
| `hashmap` | C++ `unordered_map`, Go `map`, Python `dict` | `insert`, `insert-growing`, `get-hit`, `get-miss`, `delete` |
| `stringz` | C++ `string`, Go `strings`, Python `bytes` | `compare`, `concat`, `find-byte`, `find-substring`, `cspn`, `split`, `join` |
| `fifo` | C++ `queue`, Go slice, Python `deque` | `push`, `push-growing`, `pop` |
| `linkedlist` | C++ `pmr::list`, Go `container/list` | `insert`, `search`, `remove` |
| `arena` | C++ `pmr::monotonic_buffer_resource` | `allocate`, `reset` |
| `pool` | C++ `pmr::unsynchronized_pool_resource`, Go `sync.Pool` | `release`, `reuse` |
| `filez` | C++ `fstream`, Go `bufio`, Python binary files | `read-line`, `read-all`, `write` |
| `csv` | Go `encoding/csv`, Python `csv` | `parse`, `serialize` |
| `socket` | Go `net`, Python `socket` | `connect`, `latency`, `throughput` |
| `mutex` | C++ `mutex` | `lock` |
| `condvar` | C++ `condition_variable` | `ping-pong` |
| `mpmcqueue` | C++ `queue` with `condition_variable`, Go channel, Python `queue.Queue` | `push-pop`, `handoff` |
| `thread` | C++ `thread` | `spawn-join` |
| `threadpool` | C++ `async`, Python `ThreadPoolExecutor` | `submit-wait` |
| `waitgroup` | Go `sync.WaitGroup` | `add-done` |

### Vectors

| Operation | Timed loop | Setup outside timing |
| --- | --- | --- |
| `append` | Append precomputed values | Reserve `count` slots |
| `append-growing` | Same append loop | Reserve 32 slots |
| `get` | Checked reads into an output array | Fill vector, clear output |
| `set` | Checked writes of precomputed values | Fill and zero vector |
| `pop` | Pop once per vector | Fill `count` one-element vectors with contiguous headers |

You might notice `pop` uses a bunch of vectors with one element each. If you pop all 16,384 elements off **one** vector the compiler can sometimes optimise the whole loop down to setting the length to zero. With a capacity of one my vector doesn't shrink either.

For `get`, `set` and `pop` the benchmarks mix up the indices before timing and visit each one exactly once. Only `get` and `set` have equivalent setups with Python lists.

### Maps and strings

The hashmap uses email addresses as keys, e.g. `user-42@example.com` maps to `43` (ID plus one). For `get-miss` the address ends in `.net` instead of `.com` so the key is different but exactly the same length. Lookups and deletions use separately generated keys in shuffled order.

`insert` starts with `2 * count` slots and `insert-growing` with 32 (entry count hints in C++ and Go). Both tests insert and remove one key before starting the timer. Python doesn't let you reserve space in a `dict` so there's no Python comparison for either.

The strings look like `aaa|bc|de` with anywhere from 1 to 16 leading `a` characters. Only the last byte differs for `compare`. The searches look for `|` or `|bc` and `cspn` tries each prefix length with reject sets of 1, 2, 4, 8, 16, 32 and 64 ASCII bytes.

`split` and `join` use those three fields and `|` as the delimiter. My `split` copies each field whereas Go can reuse the original string. For `concat` and `join`, C, C++ and Go allocate the string headers up front but create the strings themselves inside the timed loop.

Oddly enough, what you ran *before* `split` can make quite a difference to the result. If you're optimising it, try `--header stringz --operation split` on both builds.

### Queues and lists

Much like the vector, the FIFO starts with room for `count` elements for `push` and 32 for `push-growing`. The C++ and Python queues don't let you specify an initial capacity so the only comparison there is `pop`, emptying a full queue one item at a time.

The linked list uses 8-byte values and groups of four keys which differ only in length (1, 2, 4 and 8 bytes). `search` looks up each key once. `remove` works in insertion order so you're always removing the head.

The C and C++ benchmarks fill and empty the list before timing `insert` so they can reuse the nodes. Go allocates a new node per insert so it's left out of this comparison.

### Allocators

All the allocations here are 8 bytes. `allocate` hands out chunks from one arena per round whereas `reset` uses one allocation per arena. Otherwise after the first reset you'd just be resetting an empty arena.

The pool benchmarks write to every slot, free them all and allocate them again before timing `release` (freeing them) or `reuse` (allocating previously freed slots). The Go test fails if `sync.Pool` drops a slot.

### Files, CSV and sockets

The file and CSV tests use `alpha,beta,gamma,delta` followed by a newline (LF). The file benchmarks request a 4 KiB buffer. `read-line` reads one line at a time whereas `read-all` reads the whole file and rewinds it. Both timings are **per line**.

For `parse` the CSV rows are already in memory and none of the fields are quoted. One thing to note is that `serialize` flushes after every row whereas `write` flushes once at the end. Neither forces the data to disk.

The socket tests run locally using Unix domain stream sockets. `connect` includes creating the client socket but the server accepts the connection afterwards. For `latency` (1 byte) and `throughput` (4 KiB) the other end sends the whole batch before the timer starts. You're timing how long it takes to read data that's already there, not a round trip.
