#include <future>
#include <string_view>
#include <vector>

#include "bench.h"

// libstdc++ has no pool behind std::async, every launch::async call starts and later joins a thread.
static bool bench_submit_wait(const size_t count, uint64_t *const elapsed, uint64_t *const checksum) {
	std::vector<std::future<uint64_t>> futures;
	uint64_t sum = 0U;

	futures.reserve(count);

	const uint64_t start = bench_start();

	for (size_t i = 0U; i < count; i++) {
		const uint64_t in = i + 1U;
		futures.push_back(std::async(std::launch::async, [in] { return in; }));
	}

	for (std::future<uint64_t> &f : futures) {
		sum += f.get();
	}

	*elapsed += bench_elapsed(start);
	*checksum += sum;
	return true;
}

bool bench_run(const char *const name, const size_t count, const size_t,
	uint64_t *const elapsed, uint64_t *const checksum) {
	const std::string_view op(name);

	if (op != "submit_wait") {
		return false;
	}

	// # RUN A BATCH OF TINY TASKS AND WAIT FOR ALL OF THEM #

	return bench_submit_wait(count, elapsed, checksum);
}
