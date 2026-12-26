#include <condition_variable>
#include <memory>
#include <mutex>
#include <queue>
#include <string_view>
#include <thread>
#include <vector>

#include "bench.h"

// The standard library has no blocking queue, so this is the usual hand-rolled one.
class blocking_queue {
public:
	void push(const uint64_t value) {
		{
			std::lock_guard<std::mutex> lock(m);
			q.push(value);
		}
		cv.notify_one();
	}

	bool pop(uint64_t &value) {
		std::unique_lock<std::mutex> lock(m);
		cv.wait(lock, [this] { return !q.empty() || closed; });

		if (q.empty()) {
			return false;
		}

		value = q.front();
		q.pop();
		return true;
	}

	void close() {
		{
			std::lock_guard<std::mutex> lock(m);
			closed = true;
		}
		cv.notify_all();
	}

private:
	std::mutex m;
	std::condition_variable cv;
	std::queue<uint64_t> q;
	bool closed = false;
};

static bool bench_push_pop(blocking_queue &q, const std::vector<uint64_t> &values, std::vector<uint64_t> &out,
	uint64_t *const elapsed) {
	const uint64_t start = bench_start();

	for (const uint64_t value : values) {
		q.push(value);
	}

	for (uint64_t &value : out) {
		if (!q.pop(value)) {
			return false;
		}
	}

	*elapsed += bench_elapsed(start);
	return true;
}

static bool bench_handoff(blocking_queue &q, const std::vector<uint64_t> &values, std::vector<uint64_t> &out,
	uint64_t *const elapsed) {
	uint64_t value;
	size_t n = 0U;

	const uint64_t start = bench_start();

	std::thread producer([&q, &values] {
		for (const uint64_t v : values) {
			q.push(v);
		}
		q.close();
	});

	while (q.pop(value)) {
		if (n < out.size()) {
			out[n] = value;
		}
		n++;
	}

	producer.join();

	*elapsed += bench_elapsed(start);
	return n == out.size();
}

bool bench_run(const char *const name, const size_t count, const size_t,
	uint64_t *const elapsed, uint64_t *const checksum) {
	const std::string_view op(name);
	const bool handoff = op == "handoff";
	bool ok;

	if (!handoff && op != "push_pop") {
		return false;
	}

	std::vector<uint64_t> values(count);
	std::vector<uint64_t> out(count);

	const auto q = std::make_unique<blocking_queue>();

	for (size_t i = 0U; i < count; i++) {
		values[i] = i + 1U;
	}

	// # ONE THREAD DOING BOTH ENDS OR A PRODUCER THREAD HANDING VALUES TO THIS ONE #

	if (handoff) {
		ok = bench_handoff(*q, values, out, elapsed);
	} else {
		ok = bench_push_pop(*q, values, out, elapsed);
	}

	if (!ok) {
		return false;
	}

	// # FIFO ORDER WITH A SINGLE PRODUCER #

	for (size_t i = 0U; i < count; i++) {
		if (out[i] != values[i]) {
			return false;
		}

		*checksum += out[i];
	}

	return true;
}
