#include <stdlib.h>
#include <string.h>

#include "bench.h"
#include "threadpool.h"
#include "waitgroup.h"

typedef struct {
	task_t task;
	wait_group_t *wg;
	uint64_t in;
	uint64_t out;
} job_t;

static void echo(task_t *const task) {
	job_t *const job = (job_t *)task;

	job->out = job->in;
	(void)wait_group_done(job->wg);
}

static bool bench_submit_wait(thread_pool_t *const tp, wait_group_t *const wg, job_t *const jobs,
	const size_t count, uint64_t *const elapsed) {
	const uint64_t start = bench_start();

	if (wait_group_add(wg, count) != WAIT_GROUP_ERR_OK) {
		return false;
	}

	for (size_t i = 0U; i < count; i++) {
		if (thread_pool_submit(tp, &jobs[i].task) != THREAD_POOL_ERR_OK) {
			return false;
		}
	}

	wait_group_wait(wg);

	*elapsed += bench_elapsed(start);
	return true;
}

bool bench_run(const char *const op, const size_t count, const size_t capacity,
	uint64_t *const elapsed, uint64_t *const checksum) {
	bool ret = false;

	job_t *const jobs = (job_t *)calloc(count, sizeof(*jobs));
	wait_group_t *const wg = wait_group_init();
	thread_pool_t *const tp = thread_pool_init(capacity);

	if (jobs == NULL || wg == NULL || wg->err != WAIT_GROUP_ERR_OK || tp == NULL || tp->err != THREAD_POOL_ERR_OK) {
		goto THREAD_POOL_BENCH_TEARDOWN;
	}

	if (strcmp(op, "submit_wait") != 0) {
		goto THREAD_POOL_BENCH_TEARDOWN;
	}

	for (size_t i = 0U; i < count; i++) {
		jobs[i] = (job_t){.task = {.cb = echo}, .wg = wg, .in = (uint64_t)i + 1U, .out = 0U};
	}

	// # RUN A BATCH OF TINY TASKS ON A RUNNING POOL AND WAIT FOR ALL OF THEM #

	if (!bench_submit_wait(tp, wg, jobs, count, elapsed)) {
		goto THREAD_POOL_BENCH_TEARDOWN;
	}

	for (size_t i = 0U; i < count; i++) {
		if (jobs[i].out != jobs[i].in) {
			goto THREAD_POOL_BENCH_TEARDOWN;
		}

		*checksum += jobs[i].out;
	}

	ret = true;

THREAD_POOL_BENCH_TEARDOWN:
	thread_pool_destroy(tp, true);
	wait_group_destroy(wg, true);
	free(jobs);
	return ret;
}
