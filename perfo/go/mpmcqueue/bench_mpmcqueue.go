package main

import (
	"time"

	"headerphant/perfo/go/internal/bench"
)

//go:noinline
func new_channel(capacity int) chan uint64 {
	return make(chan uint64, capacity)
}

func bench_push_pop(ch chan uint64, values, out []uint64) (time.Duration, bool) {
	var start time.Time = bench.Start()

	for i := range values {
		ch <- values[i]
	}

	for i := range out {
		out[i] = <-ch
	}

	return bench.Elapsed(start), true
}

func bench_handoff(ch chan uint64, values, out []uint64) (time.Duration, bool) {
	var n int

	var start time.Time = bench.Start()

	go func() {
		for i := range values {
			ch <- values[i]
		}
		close(ch)
	}()

	for value := range ch {
		if n < len(out) {
			out[n] = value
		}
		n++
	}

	return bench.Elapsed(start), n == len(out)
}

func bench_run(op string, count, capacity int) (time.Duration, uint64, bool) {
	var elapsed time.Duration
	var checksum uint64
	var ok bool

	var handoff bool = op == "handoff"

	var values []uint64 = bench.NewArray[uint64](count)
	var out []uint64 = bench.NewArray[uint64](count)

	var ch chan uint64 = new_channel(capacity)

	if !handoff && op != "push_pop" {
		return 0, 0, false
	}

	for i := range values {
		values[i] = uint64(i + 1)
	}

	clear(out)

	// # ONE GOROUTINE DOING BOTH ENDS OR A PRODUCER HANDING VALUES TO THIS ONE #

	if handoff {
		elapsed, ok = bench_handoff(ch, values, out)
	} else {
		elapsed, ok = bench_push_pop(ch, values, out)
	}

	if !ok {
		return 0, 0, false
	}

	// # FIFO ORDER WITH A SINGLE PRODUCER #

	for i := range out {
		if out[i] != values[i] {
			return 0, 0, false
		}

		checksum += out[i]
	}

	return elapsed, checksum, true
}

func main() {
	bench.Run(bench_run)
}
