"""Compare native library operations."""

import os
import sys
import random
import argparse
import tempfile
import statistics
import subprocess

from pathlib import Path
from itertools import chain
from typing import NamedTuple
from contextlib import ExitStack

BENCH_IMPL = {
	"vector": {"c": "vector", "cpp": "vector", "go": "slice", "python": "list"},
	"hashmap": {"c": "hashmap", "cpp": "unordered_map", "go": "map", "python": "dict"},
	"stringz": {"c": "stringz", "cpp": "string", "go": "strings", "python": "bytes"},
	"fifo": {"c": "fifo", "cpp": "queue", "go": "slice", "python": "deque"},
	"linkedlist": {"c": "linkedlist", "cpp": "pmr::list", "go": "container/list"},
	"arena": {"c": "arena", "cpp": "monotonic_buffer_resource"},
	"pool": {"c": "pool", "cpp": "unsynchronized_pool_resource", "go": "sync.Pool"},
	"filez": {"c": "filez", "cpp": "fstream", "go": "bufio", "python": "open"},
	"csv": {"c": "csv", "go": "encoding/csv", "python": "csv"},
	"socket": {"c": "socket", "go": "net", "python": "socket"},
	"mutex": {"c": "mutex", "cpp": "mutex"},
	"condvar": {"c": "condvar", "cpp": "condition_variable"},
	"mpmcqueue": {"c": "mpmcqueue", "cpp": "queue + condition_variable", "go": "chan", "python": "queue.Queue"},
	"thread": {"c": "thread", "cpp": "thread"},
	"threadpool": {"c": "threadpool", "cpp": "async", "python": "ThreadPoolExecutor"},
	"waitgroup": {"c": "waitgroup", "go": "sync.WaitGroup"},
}

BENCH_LANG = {"c": "C", "cpp": "C++", "go": "Go", "python": "Python"}

# Implementations that support only a subset of the header's workloads.
BENCH_SUPPORTED = {
	("vector", "python"): ("get", "set"),
	("hashmap", "python"): ("get-hit", "get-miss", "delete"),
	("fifo", "cpp"): ("pop",),
	("fifo", "python"): ("pop",),
	("linkedlist", "go"): ("search", "remove"),
}

BENCH_MASK = (1 << 64) - 1
BENCH_LINE = b"alpha,beta,gamma,delta\n"
BENCH_INITIAL = 32
BENCH_PREFIXES = 16
BENCH_BATCH = 64
BENCH_RESULT_BATCH = 256
BENCH_SOCKET_BATCH = 16
BENCH_PACKET = 4096
BENCH_WORD_BYTES = 8

BENCH_DEFAULT_COUNT = 16384
BENCH_SOCKET_COUNT = 256
BENCH_THREAD_COUNT = 1024
BENCH_HEADER_COUNT = {"socket": BENCH_SOCKET_COUNT, "thread": BENCH_THREAD_COUNT, "threadpool": BENCH_THREAD_COUNT}
BENCH_WARMUP_ROUNDS = 4
BENCH_POOL_WORKERS = 4

BENCH_MIB = 1 << 20
BENCH_NS = 1_000_000_000


class Job(NamedTuple):
	"""Arguments and per-round checks for one benchmark operation."""

	kernel: str
	count: int
	batch: int
	param: int
	expected: int
	size: int


def workloads(n: int):
	total = n * (n + 1) // 2
	batch = min(BENCH_BATCH, n)

	# Kernel, setup parameter, expected checksum per round, bytes per operation.
	return {
		"vector": {
			"append": ("append", n, total, 0),
			"append-growing": ("append", BENCH_INITIAL, total, 0),
			"get": ("get", n, total, 0),
			"set": ("set", n, total, 0),
			"pop": ("pop", 1, n, 0),
		},

		"hashmap": {
			"insert": ("insert", n * 2, total, 0),
			"insert-growing": ("insert", BENCH_INITIAL, total, 0),
			"get-hit": ("get", n, total, 0),
			"get-miss": ("get", n * 2, 0, 0),
			"delete": ("delete", n * 2, n, 0),
		},

		"stringz": {
			op: (op.replace("-", "_"), BENCH_PREFIXES, n, 0)
			for op in ("compare", "concat", "find-byte", "find-substring", "cspn", "split", "join")
		},

		"fifo": {
			"push": ("push", n, total, 0),
			"push-growing": ("push", BENCH_INITIAL, total, 0),
			"pop": ("pop", n, total, 0),
		},

		"linkedlist": {op: (op, batch, total, 0) for op in ("insert", "search", "remove")},
		"arena": {
			"allocate": ("allocate", n, n, 0),
			"reset": ("reset", 1, n, 0),
		},
		"pool": {op: (op, batch, n, 0) for op in ("release", "reuse")},
		"mutex": {"lock": ("lock", 1, n, 0)},
		"condvar": {"ping-pong": ("ping_pong", 1, n, 0)},
		"mpmcqueue": {op: (op.replace("-", "_"), n, total, 0) for op in ("push-pop", "handoff")},
		"thread": {"spawn-join": ("spawn_join", 1, total, 0)},
		"threadpool": {"submit-wait": ("submit_wait", BENCH_POOL_WORKERS, total, 0)},
		"waitgroup": {"add-done": ("add_done", 1, n, 0)},

		"filez": {
			op: (op.replace("-", "_"), len(BENCH_LINE), n, len(BENCH_LINE))
			for op in ("read-line", "read-all", "write")
		},
		"csv": {op: (op, len(BENCH_LINE), n, len(BENCH_LINE)) for op in ("parse", "serialize")},

		"socket": {
			"connect": ("connect", 1, n, 0),
			"latency": ("recv", 1, n, 1),
			"throughput": ("recv", BENCH_PACKET, n, BENCH_PACKET),
		},
	}


def selected_operations(args):
	for header in args.header or BENCH_IMPL:
		count = args.count or BENCH_HEADER_COUNT.get(header, BENCH_DEFAULT_COUNT)

		for op, workload in workloads(count)[header].items():
			if args.operation and op not in args.operation:
				continue

			yield header, op, count, workload


def selected(args):
	for header, op, count, workload in selected_operations(args):
		kernel, param, expected, size = workload
		batch = min(count, BENCH_RESULT_BATCH) if op in ("concat", "join", "split", "parse") else count
		languages = []

		for lang in BENCH_IMPL[header]:
			if args.language and lang not in args.language:
				continue

			supported = BENCH_SUPPORTED.get((header, lang))
			if supported and op not in supported:
				continue

			languages.append(lang)

		if languages and "c" not in languages and not args.list:
			languages.insert(0, "c")

		for lang in languages:
			yield (header, op, lang), Job(kernel, count, batch, param, expected, size)


def command(header, lang):
	if lang == "python":
		return [sys.executable, "-B", "-m", f"perfo.python.bench_{header}", "--batch"]

	suffix = "" if lang == "c" else f"_{lang}"
	return [f"build/bench_{header}{suffix}", "--batch"]


def main() -> int:
	operations = sorted({op for ops in workloads(1).values() for op in ops})

	parser = argparse.ArgumentParser(description="Compare native library operations.")
	parser.add_argument("--header", choices=BENCH_IMPL, action="append")
	parser.add_argument("--language", choices=BENCH_LANG, action="append", help="Comparisons always include C.")
	parser.add_argument("--operation", choices=operations, action="append")
	parser.add_argument("--count", type=int)
	parser.add_argument("--rounds", type=int, default=4)
	parser.add_argument("--samples", type=int, default=5)
	parser.add_argument("--include-faults", action="store_true",
		help="Report page faults separately for priming and measured runs on stderr.")
	parser.add_argument("--list", action="store_true", help="List matching workloads without building.")
	args = parser.parse_args()

	if args.count is not None and (args.count <= 0 or args.count & (args.count - 1)):
		parser.error("--count must be a positive power of two")

	if args.rounds <= 0 or args.samples <= 0:
		parser.error("--rounds and --samples must be positive")

	jobs = dict(selected(args))
	if not jobs:
		parser.error("no matching benchmarks")

	if args.list:
		for header, op, lang in jobs:
			print(header, op, BENCH_LANG[lang], BENCH_IMPL[header][lang])

		return 0

	root = Path(__file__).resolve().parent.parent
	targets = sorted({command(header, lang)[0] for header, _, lang in jobs if lang != "python"})
	if targets:
		subprocess.run(["make", "-s", *targets], cwd=root, check=True)

	cpu = min(os.sched_getaffinity(0))
	os.sched_setaffinity(0, {cpu})
	print(f"BENCH: running all workers on CPU {cpu}", file=sys.stderr)

	with tempfile.TemporaryDirectory() as directory:
		path = Path(directory) / "rows"
		return measure(args, jobs, root, path)


def measure(args, jobs, root, path):
	headers = {}

	for header, op, lang in jobs:
		headers.setdefault(header, {})[op, lang] = []

	# ONE WORKER PER LANGUAGE AND UTILITY #

	for header, group in headers.items():
		if header == "filez":
			path.write_bytes(BENCH_LINE * (args.count or BENCH_DEFAULT_COUNT))
		elif ("parse", "c") in group:
			path.write_bytes(BENCH_LINE * jobs[header, "parse", "c"].batch)

		languages = dict.fromkeys(lang for _, lang in group)

		with ExitStack() as stack:
			workers = start_workers(stack, root, path, header, languages)

			if not run_samples(args, jobs, header, group, workers):
				return 1

		for lang, worker in workers.items():
			if worker.returncode:
				print(f"BENCH: {header} {lang} exited with {worker.returncode}", file=sys.stderr)
				return 1

	report(args, jobs, headers)
	return 0


def start_workers(stack, root, path, header, languages):
	workers = {}

	for lang in languages:
		output = path.with_name(header)
		env = dict(os.environ, BENCH_FILE=str(path), BENCH_OUTPUT=str(output), GOMAXPROCS="1")

		workers[lang] = stack.enter_context(subprocess.Popen(command(header, lang), cwd=root, env=env,
			stdin=subprocess.PIPE, stdout=subprocess.PIPE, text=True))

	return workers


def run_request(worker, header, op, lang, job, rounds):
	repeats = rounds * (job.count // job.batch)

	print(job.kernel, job.batch, repeats, job.param, file=worker.stdin, flush=True)

	line = worker.stdout.readline()
	if not line:
		print(f"BENCH: failed: {header} {op} {lang}", file=sys.stderr)
		return None

	elapsed, checksum, width, batches, minor, major = map(int, line.split())

	# TIMED BATCH COUNT AND CHECKSUM ACROSS ALL ROUNDS #

	batch_size = job.batch
	if header in ("linkedlist", "pool"):
		batch_size = job.param
	elif header == "socket":
		batch_size = min(job.count, BENCH_SOCKET_BATCH)

	if batches != rounds * (job.count // batch_size):
		print(f"BENCH: unexpected batch count for {header} {op} {lang}: {batches}", file=sys.stderr)
		return None

	expected = rounds * job.expected & BENCH_MASK
	if elapsed <= 0 or width != BENCH_WORD_BYTES or checksum != expected:
		print(f"BENCH: invalid result from {header} {op} {lang}: {line.strip()}", file=sys.stderr)
		return None

	return elapsed, minor, major


def run_samples(args, jobs, header, group, workers):
	# Language selection must not affect the shuffle of the same operations.
	op_rng = random.Random(0)
	lang_rng = random.Random(1)

	by_op = {}
	faults = {}

	for op, lang in group:
		by_op.setdefault(op, []).append((op, lang))

	order = list(by_op.values())

	# SHARED OPERATION ORDER WITH A LANGUAGE SHUFFLE PER OPERATION #

	for sample in range(args.samples + 1):
		op_rng.shuffle(order)
		for implementations in order:
			lang_rng.shuffle(implementations)

		for op, lang in chain.from_iterable(order):
			job = jobs[header, op, lang]
			worker = workers[lang]

			# INITIAL WARMUP PASS EXCLUDED FROM THE MEDIAN #

			if sample == 0:
				warmup = max(args.rounds, BENCH_WARMUP_ROUNDS)
				if run_request(worker, header, op, lang, job, warmup) is None:
					return False

				continue

			# Absorb allocator churn from the previous operation in this worker.
			prime = run_request(worker, header, op, lang, job, 1)
			if prime is None:
				return False

			# MEASURED ROUNDS AFTER A SINGLE PRIMING ROUND #

			result = run_request(worker, header, op, lang, job, args.rounds)
			if result is None:
				return False

			elapsed, minor, major = result
			group[op, lang].append(elapsed / (job.count * args.rounds))

			if args.include_faults:
				pmin, pmaj, mmin, mmaj = faults.get((op, lang), (0, 0, 0, 0))
				faults[op, lang] = pmin + prime[1], pmaj + prime[2], mmin + minor, mmaj + major

	for (op, lang), (pmin, pmaj, mmin, mmaj) in sorted(faults.items()):
		print(f"BENCH: {header} {op} {BENCH_LANG[lang]} page faults (minor/major): "
			f"priming {pmin}/{pmaj}, measured {mmin}/{mmaj}", file=sys.stderr)

	return True


def report(args, jobs, headers):
	compare = any(lang != "c" for _, _, lang in jobs)

	print(f"BENCH: {args.rounds} rounds, {args.samples} samples")
	if compare:
		print("C's median time relative to each column. Negative means C took less time, positive means it took more.")

	for header, group in headers.items():
		print(f"\n#### `{header}.h`\n")

		if compare:
			report_percentages(group)
		else:
			report_timings(header, jobs, group)


def report_percentages(group):
	medians = {}

	for (op, lang), times in group.items():
		medians.setdefault(op, {})[lang] = statistics.median(times)

	languages = [lang for lang in BENCH_LANG if lang != "c"]
	columns = " | ".join(BENCH_LANG[lang] for lang in languages)

	print(f"| Operation | {columns} |")
	print("| --- |" + " ---: |" * len(languages))

	for op, row in medians.items():
		c_time = row["c"]
		cells = []

		for lang in languages:
			if lang not in row:
				cells.append("-")
				continue

			other_time = row[lang]
			delta = (c_time - other_time) / other_time * 100
			cells.append(f"{delta:+,.1f}%")

		print(f"| `{op}` | {' | '.join(cells)} |")


def report_timings(header, jobs, group):
	print("| Operation | Implementation | Count | Median ns/op | Min | Max | MiB/s |")
	print("| --- | --- | ---: | ---: | ---: | ---: | ---: |")

	for (op, lang), times in group.items():
		label = f"{BENCH_LANG[lang]} {BENCH_IMPL[header][lang]}"
		job = jobs[header, op, lang]
		median = statistics.median(times)
		rate = f"{job.size * BENCH_NS / BENCH_MIB / median:.2f}" if job.size else ""

		print(f"| `{op}` | {label} | {job.count} | {median:.2f} | {min(times):.2f} | {max(times):.2f} | {rate} |")


if __name__ == "__main__":
	raise SystemExit(main())
