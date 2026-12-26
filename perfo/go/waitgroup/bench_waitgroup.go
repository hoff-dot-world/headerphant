package main

import (
	"sync"
	"time"

	"headerphant/perfo/go/internal/bench"
)

//go:noinline
func new_wait_group() *sync.WaitGroup {
	return &sync.WaitGroup{}
}

func bench_add_done(wg *sync.WaitGroup, count int) (time.Duration, uint64) {
	var finished uint64

	var start time.Time = bench.Start()

	for i := 0; i < count; i++ {
		wg.Add(1)
		wg.Done()
		finished++
	}

	wg.Wait()

	return bench.Elapsed(start), finished
}

func bench_run(op string, count, capacity int) (time.Duration, uint64, bool) {
	var elapsed time.Duration
	var checksum uint64

	if op != "add_done" || capacity != 1 {
		return 0, 0, false
	}

	// # UNCONTENDED ADD AND DONE PAIRS #

	elapsed, checksum = bench_add_done(new_wait_group(), count)

	return elapsed, checksum, true
}

func main() {
	bench.Run(bench_run)
}
