#undef NDEBUG // Keep test assertions enabled in every build.
#include <assert.h>
#include <stdatomic.h>
#include <stdbool.h>
#include <stdint.h>
#include <stdio.h>
#include <string.h>
#include <unistd.h>

#include "thread.h"
#include "waitgroup.h"

#define WORKERS 8U
#define WAITERS 8U
#define ROUNDS 2000U
#define PATIENCE 100000U
#define WATCHDOG_SECONDS 60U

typedef struct {
	wait_group_t *wg;
	atomic_bool done;
} waiter_t;

typedef struct {
	wait_group_t *wg;
	size_t result;
	wait_group_err_e ret;
} worker_t;

static void *wait_once(void *const arg) {
	waiter_t *const w = (waiter_t *)arg;

	wait_group_wait(w->wg);
	atomic_store(&w->done, true);
	return NULL;
}

static void *work(void *const arg) {
	worker_t *const w = (worker_t *)arg;

	// A plain write that the waiting thread only sees if done and wait synchronize.
	for (size_t i = 0U; i < ROUNDS; i++) {
		w->result += i;
		if (i % 256U == 0U) {
			thread_yield();
		}
	}

	w->ret = wait_group_done(w->wg);
	return NULL;
}

// Fails the test instead of hanging in thread_join if a waiter never wakes up.
static void wait_until_done(waiter_t *const waiters, const size_t count) {
	for (size_t i = 0U; i < count; i++) {
		for (size_t j = 0U; j < PATIENCE && !atomic_load(&waiters[i].done); j++) {
			thread_yield();
		}
		assert(atomic_load(&waiters[i].done));
	}
}

static void pinit_ops(void) {
	wait_group_t wg;

	printf("[HEADERPHANT] (waitgroup): Checking zeroed objects and in-place initialization...");

	wait_group_destroy(NULL, false);
	wait_group_destroy(NULL, true);

	memset(&wg, 0, sizeof(wg));
	wait_group_destroy(&wg, false);
	wait_group_destroy(&wg, false);

	wait_group_pinit(&wg);
	assert(wg.err == WAIT_GROUP_ERR_OK);
	// done fails only on a count of zero, so this checks the starting count without changing it.
	assert(wait_group_done(&wg) == WAIT_GROUP_ERR_IVARG);
	wait_group_destroy(&wg, false);
	wait_group_destroy(&wg, false);

	// Reset objects can be initialized again.
	wait_group_pinit(&wg);
	assert(wg.err == WAIT_GROUP_ERR_OK);
	wait_group_destroy(&wg, false);

	printf("PASS\n");
}

static void counting_ops(void) {
	printf("[HEADERPHANT] (waitgroup): Counting up and down on one thread...");

	wait_group_t *const wg = wait_group_init();
	assert(wg != NULL && wg->err == WAIT_GROUP_ERR_OK);

	// Nothing to wait for yet.
	wait_group_wait(wg);

	// Exactly three done calls succeed afterwards, so adding zero changed nothing.
	assert(wait_group_add(wg, 3U) == WAIT_GROUP_ERR_OK);
	assert(wait_group_add(wg, 0U) == WAIT_GROUP_ERR_OK);
	for (size_t i = 0U; i < 3U; i++) {
		assert(wait_group_done(wg) == WAIT_GROUP_ERR_OK);
	}
	wait_group_wait(wg);

	// More done calls than add-ed units is a bug the caller gets told about.
	assert(wait_group_done(wg) == WAIT_GROUP_ERR_IVARG);

	// The overflowing add must leave the count at one: one done succeeds, the next fails.
	assert(wait_group_add(wg, 1U) == WAIT_GROUP_ERR_OK);
	assert(wait_group_add(wg, SIZE_MAX) == WAIT_GROUP_ERR_IVARG);
	assert(wait_group_done(wg) == WAIT_GROUP_ERR_OK);
	assert(wait_group_done(wg) == WAIT_GROUP_ERR_IVARG);

	assert(wait_group_add(NULL, 1U) == WAIT_GROUP_ERR_IVARG);
	assert(wait_group_done(NULL) == WAIT_GROUP_ERR_IVARG);
	wait_group_wait(NULL);

	wait_group_destroy(wg, true);

	printf("PASS\n");
}

static void blocking_ops(void) {
	wait_group_t wg;
	thread_t t;
	waiter_t w = {.wg = &wg};

	printf("[HEADERPHANT] (waitgroup): Waiting sleeps until the last done...");

	atomic_init(&w.done, false);

	wait_group_pinit(&wg);
	assert(wg.err == WAIT_GROUP_ERR_OK);
	assert(wait_group_add(&wg, 2U) == WAIT_GROUP_ERR_OK);

	thread_pinit(&t, wait_once, &w);
	assert(t.err == THREAD_ERR_OK);

	// Give the waiter plenty of chances to return early.
	for (size_t i = 0U; i < 1000U; i++) {
		thread_yield();
	}
	assert(!atomic_load(&w.done));

	// One down, one to go, so the waiter keeps sleeping.
	assert(wait_group_done(&wg) == WAIT_GROUP_ERR_OK);
	for (size_t i = 0U; i < 1000U; i++) {
		thread_yield();
	}
	assert(!atomic_load(&w.done));

	assert(wait_group_done(&wg) == WAIT_GROUP_ERR_OK);
	wait_until_done(&w, 1U);

	thread_destroy(&t, false);
	wait_group_destroy(&wg, false);

	printf("PASS\n");
}

static void waiters_ops(void) {
	wait_group_t wg;
	thread_t threads[WAITERS];
	waiter_t waiters[WAITERS];

	printf("[HEADERPHANT] (waitgroup): The last done wakes %u waiting threads...", WAITERS);

	wait_group_pinit(&wg);
	assert(wg.err == WAIT_GROUP_ERR_OK);
	assert(wait_group_add(&wg, 1U) == WAIT_GROUP_ERR_OK);

	for (size_t i = 0U; i < WAITERS; i++) {
		waiters[i].wg = &wg;
		atomic_init(&waiters[i].done, false);

		thread_pinit(&threads[i], wait_once, &waiters[i]);
		assert(threads[i].err == THREAD_ERR_OK);
	}

	for (size_t i = 0U; i < 1000U; i++) {
		thread_yield();
	}

	assert(wait_group_done(&wg) == WAIT_GROUP_ERR_OK);
	wait_until_done(waiters, WAITERS);

	for (size_t i = 0U; i < WAITERS; i++) {
		thread_destroy(&threads[i], false);
	}
	wait_group_destroy(&wg, false);

	printf("PASS\n");
}

static void fan_in_ops(void) {
	const size_t expected = (size_t)ROUNDS * (ROUNDS - 1U) / 2U;
	wait_group_t wg;
	thread_t threads[WORKERS];
	worker_t workers[WORKERS];

	printf("[HEADERPHANT] (waitgroup): Waiting for %u workers twice with the same wait group...", WORKERS);

	wait_group_pinit(&wg);
	assert(wg.err == WAIT_GROUP_ERR_OK);

	// A wait group that reached zero can be used for the next batch.
	for (size_t batch = 0U; batch < 2U; batch++) {
		assert(wait_group_add(&wg, WORKERS) == WAIT_GROUP_ERR_OK);

		for (size_t i = 0U; i < WORKERS; i++) {
			workers[i] = (worker_t){.wg = &wg, .result = 0U, .ret = WAIT_GROUP_ERR_UNKNOWN};

			thread_pinit(&threads[i], work, &workers[i]);
			assert(threads[i].err == THREAD_ERR_OK);
		}

		wait_group_wait(&wg);

		// Every worker's done came before wait returned, so the count is back at zero.
		assert(wait_group_done(&wg) == WAIT_GROUP_ERR_IVARG);

		// Read the results before joining, so only the wait group makes them visible.
		for (size_t i = 0U; i < WORKERS; i++) {
			assert(workers[i].result == expected);
		}

		// ret is written after wait_group_done returns, so it needs the join.
		for (size_t i = 0U; i < WORKERS; i++) {
			thread_destroy(&threads[i], false);
			assert(workers[i].ret == WAIT_GROUP_ERR_OK);
		}
	}

	wait_group_destroy(&wg, false);

	printf("PASS\n");
}

int main(void) {
	// A broken wait hangs instead of failing an assert, so kill the test instead of waiting forever.
	alarm(WATCHDOG_SECONDS);

	pinit_ops();
	counting_ops();
	blocking_ops();
	waiters_ops();
	fan_in_ops();
	return 0;
}
