#include <string.h>

#include "bench.h"
#include "waitgroup.h"

static bool bench_add_done(wait_group_t *const wg, const size_t count, uint64_t *const elapsed,
	uint64_t *const checksum) {
	uint64_t finished = 0U;

	const uint64_t start = bench_start();

	for (size_t i = 0U; i < count; i++) {
		if (wait_group_add(wg, 1U) != WAIT_GROUP_ERR_OK || wait_group_done(wg) != WAIT_GROUP_ERR_OK) {
			return false;
		}
		finished++;
	}

	wait_group_wait(wg);

	*elapsed += bench_elapsed(start);
	*checksum += finished;
	return wg->count == 0U;
}

bool bench_run(const char *const op, const size_t count, const size_t capacity,
	uint64_t *const elapsed, uint64_t *const checksum) {
	bool ret = false;

	wait_group_t *const wg = wait_group_init();

	if (wg == NULL || wg->err != WAIT_GROUP_ERR_OK || capacity != 1U || strcmp(op, "add_done") != 0) {
		goto WAIT_GROUP_BENCH_TEARDOWN;
	}

	// # UNCONTENDED ADD AND DONE PAIRS #

	ret = bench_add_done(wg, count, elapsed, checksum);

WAIT_GROUP_BENCH_TEARDOWN:
	wait_group_destroy(wg, true);
	return ret;
}
