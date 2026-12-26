"""Blocking queue operations."""

import queue
import threading

from . import bench

# queue.Queue.shutdown needs Python 3.13, so the producer ends with a sentinel instead.
DONE = None


def bench_push_pop(q, values, out, count):
	start = bench.start()

	for i in range(count):
		q.put(values[i])

	for i in range(count):
		out[i] = q.get()

	elapsed = bench.elapsed(start)

	return elapsed, True


def produce(q, values):
	for value in values:
		q.put(value)

	q.put(DONE)


def bench_handoff(q, values, out, count):
	n = 0

	start = bench.start()

	producer = threading.Thread(target=produce, args=(q, values))
	producer.start()

	while (value := q.get()) is not DONE:
		if n < count:
			out[n] = value
		n += 1

	producer.join()

	elapsed = bench.elapsed(start)

	return elapsed, n == count


def bench_run(op: str, count: int, _capacity: int):
	checksum = 0

	if op not in ("push_pop", "handoff"):
		return 0, None

	values = [0] * count
	out = [0] * count

	q = queue.Queue()

	for i in range(count):
		values[i] = i + 1

	# ONE THREAD DOING BOTH ENDS OR A PRODUCER THREAD HANDING VALUES TO THIS ONE #

	if op == "handoff":
		elapsed, ok = bench_handoff(q, values, out, count)
	else:
		elapsed, ok = bench_push_pop(q, values, out, count)

	if not ok:
		return 0, None

	# FIFO ORDER WITH A SINGLE PRODUCER #

	for i in range(count):
		if out[i] != values[i]:
			return elapsed, None

		checksum += out[i]

	return elapsed, checksum


if __name__ == "__main__":
	bench.run(bench_run)
