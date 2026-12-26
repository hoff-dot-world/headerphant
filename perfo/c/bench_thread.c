#include <stdint.h>
#include <string.h>

#include "bench.h"
#include "thread.h"

static void *echo(void *const arg) {
	return arg;
}

static bool bench_spawn_join(const size_t count, uint64_t *const elapsed, uint64_t *const checksum) {
	thread_t t;
	void *ret;

	uint64_t sum = 0U;

	const uint64_t start = bench_start();

	for (size_t i = 0U; i < count; i++) {
		thread_pinit(&t, echo, (void *)(uintptr_t)(i + 1U));
		if (t.err != THREAD_ERR_OK) {
			return false;
		}

		thread_join(&t, &ret);
		if (t.err != THREAD_ERR_OK) {
			return false;
		}

		sum += (uintptr_t)ret;
	}

	*elapsed += bench_elapsed(start);
	*checksum += sum;
	return true;
}

bool bench_run(const char *const op, const size_t count, const size_t capacity,
	uint64_t *const elapsed, uint64_t *const checksum) {
	if (strcmp(op, "spawn_join") != 0 || capacity != 1U) {
		return false;
	}

	// # START ONE THREAD AND WAIT FOR ITS RESULT #

	return bench_spawn_join(count, elapsed, checksum);
}
