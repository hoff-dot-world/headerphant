#include <memory>
#include <mutex>
#include <string_view>

#include "bench.h"

static bool bench_lock(std::mutex &m, const size_t count, uint64_t *const elapsed, uint64_t *const checksum) {
	uint64_t counter = 0U;

	const uint64_t start = bench_start();

	for (size_t i = 0U; i < count; i++) {
		m.lock();
		counter++;
		m.unlock();
	}

	*elapsed += bench_elapsed(start);
	*checksum += counter;
	return true;
}

bool bench_run(const char *const name, const size_t count, const size_t capacity,
	uint64_t *const elapsed, uint64_t *const checksum) {
	const std::string_view op(name);

	if (op != "lock" || capacity != 1U) {
		return false;
	}

	// # UNCONTENDED LOCK AND UNLOCK PAIRS #

	const auto m = std::make_unique<std::mutex>();
	return bench_lock(*m, count, elapsed, checksum);
}
