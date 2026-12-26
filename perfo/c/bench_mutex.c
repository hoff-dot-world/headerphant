#include <string.h>

#include "bench.h"
#include "mutex.h"

static bool bench_lock(mutex_t *const m, const size_t count, uint64_t *const elapsed, uint64_t *const checksum) {
	uint64_t counter = 0U;

	const uint64_t start = bench_start();

	for (size_t i = 0U; i < count; i++) {
		mutex_lock(m);
		counter++;
		mutex_unlock(m);
	}

	*elapsed += bench_elapsed(start);
	*checksum += counter;
	return true;
}

bool bench_run(const char *const op, const size_t count, const size_t capacity,
	uint64_t *const elapsed, uint64_t *const checksum) {
	bool ret = false;

	mutex_t *const m = mutex_init();

	if (m == NULL || m->err != MUTEX_ERR_OK || capacity != 1U || strcmp(op, "lock") != 0) {
		goto MUTEX_BENCH_TEARDOWN;
	}

	// # UNCONTENDED LOCK AND UNLOCK PAIRS #

	ret = bench_lock(m, count, elapsed, checksum);

MUTEX_BENCH_TEARDOWN:
	mutex_destroy(m, true);
	return ret;
}
