#include <string.h>

#include "bench.h"
#include "condvar.h"
#include "mutex.h"
#include "thread.h"

typedef struct {
	mutex_t m;
	condvar_t cv;
	size_t turn;
	size_t count;
} table_t;

static void *bench_reply(void *const arg) {
	table_t *const t = (table_t *)arg;

	mutex_lock(&t->m);
	for (size_t i = 0U; i < t->count; i++) {
		while (t->turn % 2U == 0U) {
			condvar_wait(&t->cv, &t->m);
		}
		t->turn++;
		condvar_notify_one(&t->cv);
	}
	mutex_unlock(&t->m);

	return NULL;
}

static bool bench_ping_pong(table_t *const t, uint64_t *const elapsed, uint64_t *const checksum) {
	thread_t other;

	thread_pinit(&other, bench_reply, t);
	if (other.err != THREAD_ERR_OK) {
		return false;
	}

	const uint64_t start = bench_start();

	mutex_lock(&t->m);
	for (size_t i = 0U; i < t->count; i++) {
		t->turn++;
		condvar_notify_one(&t->cv);

		while (t->turn % 2U == 1U) {
			condvar_wait(&t->cv, &t->m);
		}
	}
	mutex_unlock(&t->m);

	*elapsed += bench_elapsed(start);

	thread_destroy(&other, false);

	*checksum += t->turn / 2U;
	return true;
}

bool bench_run(const char *const op, const size_t count, const size_t capacity,
	uint64_t *const elapsed, uint64_t *const checksum) {
	bool ret = false;

	table_t *const t = (table_t *)malloc(sizeof(*t));
	if (t == NULL) {
		return false;
	}

	*t = (table_t){.count = count};
	mutex_pinit(&t->m);
	condvar_pinit(&t->cv);

	if (t->m.err != MUTEX_ERR_OK || t->cv.err != CONDVAR_ERR_OK || capacity != 1U || strcmp(op, "ping_pong") != 0) {
		goto CONDVAR_BENCH_TEARDOWN;
	}

	// # HAND A TURN TO ANOTHER THREAD AND WAIT FOR IT TO COME BACK #

	ret = bench_ping_pong(t, elapsed, checksum);

CONDVAR_BENCH_TEARDOWN:
	condvar_destroy(&t->cv, false);
	mutex_destroy(&t->m, false);
	free(t);
	return ret;
}
