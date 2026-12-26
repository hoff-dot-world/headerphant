"""Thread pool operations."""

from concurrent.futures import ThreadPoolExecutor

from . import bench


def echo(value):
	return value


def bench_submit_wait(pool, values):
	start = bench.start()

	futures = [pool.submit(echo, value) for value in values]
	out = [f.result() for f in futures]

	elapsed = bench.elapsed(start)

	return elapsed, out


def bench_run(op: str, count: int, capacity: int):
	if op != "submit_wait":
		return 0, None

	values = [i + 1 for i in range(count)]

	with ThreadPoolExecutor(max_workers=capacity) as pool:
		# Warm the workers up before timing, the C pool starts all of its threads in thread_pool_init.
		list(pool.map(echo, range(capacity)))

		# RUN A BATCH OF TINY TASKS ON A RUNNING POOL AND WAIT FOR ALL OF THEM #

		elapsed, out = bench_submit_wait(pool, values)

	if out != values:
		return elapsed, None

	return elapsed, sum(out)


if __name__ == "__main__":
	bench.run(bench_run)
