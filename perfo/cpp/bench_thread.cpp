#include <string_view>
#include <thread>

#include "bench.h"

static bool bench_spawn_join(const size_t count, uint64_t *const elapsed, uint64_t *const checksum) {
	uint64_t sum = 0U;

	const uint64_t start = bench_start();

	for (size_t i = 0U; i < count; i++) {
		uint64_t ret = 0U;
		const uint64_t arg = i + 1U;

		std::thread t([&ret, arg] { ret = arg; });
		t.join();

		sum += ret;
	}

	*elapsed += bench_elapsed(start);
	*checksum += sum;
	return true;
}

bool bench_run(const char *const name, const size_t count, const size_t capacity,
	uint64_t *const elapsed, uint64_t *const checksum) {
	const std::string_view op(name);

	if (op != "spawn_join" || capacity != 1U) {
		return false;
	}

	// # START ONE THREAD AND WAIT FOR ITS RESULT #

	return bench_spawn_join(count, elapsed, checksum);
}
