#undef NDEBUG // Keep test assertions enabled in every build.
#include <assert.h>
#include <stdatomic.h>
#include <stdbool.h>
#include <stdint.h>
#include <stdio.h>
#include <string.h>
#include <unistd.h>

#include "thread.h"
#include "threadpool.h"
#include "waitgroup.h"

#define WORKERS 4U
#define TASKS 1000U
#define QUEUED 64U
#define DEPTH 8U
#define PATIENCE 100000U
#define WATCHDOG_SECONDS 60U

// The task comes first, so a task pointer is also a pointer to its job.
typedef struct {
	task_t task;
	wait_group_t *wg;
	size_t runs;
} job_t;

typedef struct {
	task_t task;
	size_t id;
	size_t *order;
	size_t *next;
} ordered_t;

typedef struct {
	task_t task;
	atomic_bool *release;
	atomic_bool timed_out;
} blocker_t;

typedef struct {
	task_t task;
	atomic_size_t *arrived;
	atomic_bool missed;
} barrier_t;

typedef struct {
	task_t task;
	bool ran;
} flag_t;

typedef struct node_s node_t;
typedef struct {
	thread_pool_t *tp;
	wait_group_t *wg;
	node_t *nodes;
	atomic_size_t used;
	atomic_bool failed;
} tree_t;

struct node_s {
	task_t task;
	tree_t *tree;
	size_t depth;
};

static void run_flag(task_t *const task) {
	((flag_t *)task)->ran = true;
}

static void run_job(task_t *const task) {
	job_t *const job = (job_t *)task;

	job->runs++;
	assert(wait_group_done(job->wg) == WAIT_GROUP_ERR_OK);
}

static void run_ordered(task_t *const task) {
	ordered_t *const o = (ordered_t *)task;

	// Only safe because these tests use a single worker.
	o->order[(*o->next)++] = o->id;
}

static void run_blocker(task_t *const task) {
	blocker_t *const b = (blocker_t *)task;

	for (size_t i = 0U; i < PATIENCE && !atomic_load(b->release); i++) {
		thread_yield();
	}
	if (!atomic_load(b->release)) {
		atomic_store(&b->timed_out, true);
	}
}

// Every task waits until all WORKERS tasks are running at the same time.
static void run_barrier(task_t *const task) {
	barrier_t *const b = (barrier_t *)task;

	atomic_fetch_add(b->arrived, 1U);
	for (size_t i = 0U; i < PATIENCE && atomic_load(b->arrived) < WORKERS; i++) {
		thread_yield();
	}
	if (atomic_load(b->arrived) < WORKERS) {
		atomic_store(&b->missed, true);
	}
}

static void spawn_node(tree_t *const tree, const size_t depth);

static void run_node(task_t *const task) {
	node_t *const node = (node_t *)task;

	if (node->depth < DEPTH) {
		spawn_node(node->tree, node->depth + 1U);
		spawn_node(node->tree, node->depth + 1U);
	}
	assert(wait_group_done(node->tree->wg) == WAIT_GROUP_ERR_OK);
}

// Add before submitting, so the count can never hit zero while work is still coming.
static void spawn_node(tree_t *const tree, const size_t depth) {
	node_t *const node = &tree->nodes[atomic_fetch_add(&tree->used, 1U)];

	*node = (node_t){.task = {.cb = run_node}, .tree = tree, .depth = depth};

	assert(wait_group_add(tree->wg, 1U) == WAIT_GROUP_ERR_OK);
	if (thread_pool_submit(tree->tp, &node->task) != THREAD_POOL_ERR_OK) {
		atomic_store(&tree->failed, true);
		assert(wait_group_done(tree->wg) == WAIT_GROUP_ERR_OK);
	}
}

static void callback_ops(void) {
	flag_t flag = {.task = {.cb = run_flag}, .ran = false};
	task_callback_t cb = flag.task.cb;

	printf("[HEADERPHANT] (threadpool): Calling a task callback directly...");

	cb(&flag.task);
	assert(flag.ran);

	printf("PASS\n");
}

static void pinit_ops(void) {
	thread_pool_t tp;

	printf("[HEADERPHANT] (threadpool): Checking invalid sizes, zeroed objects and in-place initialization...");

	thread_pool_destroy(NULL, false);
	thread_pool_destroy(NULL, true);
	thread_pool_stop(NULL);

	memset(&tp, 0, sizeof(tp));
	thread_pool_stop(&tp);
	thread_pool_destroy(&tp, false);
	thread_pool_destroy(&tp, false);

	thread_pool_pinit(&tp, 0U);
	assert(tp.err == THREAD_POOL_ERR_IVARG);
	thread_pool_destroy(&tp, false);

	thread_pool_pinit(&tp, WORKERS);
	assert(tp.err == THREAD_POOL_ERR_OK);
	assert(tp.workers != NULL && tp.workers_count == WORKERS);
	thread_pool_stop(&tp);
	thread_pool_stop(&tp);
	thread_pool_destroy(&tp, false);
	thread_pool_destroy(&tp, false);

	// Reset objects can be initialized again, and destroy stops a running pool.
	thread_pool_pinit(&tp, WORKERS);
	assert(tp.err == THREAD_POOL_ERR_OK);
	thread_pool_destroy(&tp, false);

	printf("PASS\n");
}

static void run_ops(void) {
	static job_t jobs[TASKS];
	wait_group_t wg;

	printf("[HEADERPHANT] (threadpool): %u workers running %u tasks exactly once...", WORKERS, TASKS);

	wait_group_pinit(&wg);
	assert(wg.err == WAIT_GROUP_ERR_OK);

	thread_pool_t *const tp = thread_pool_init(WORKERS);
	assert(tp != NULL && tp->err == THREAD_POOL_ERR_OK);

	assert(wait_group_add(&wg, TASKS) == WAIT_GROUP_ERR_OK);
	for (size_t i = 0U; i < TASKS; i++) {
		jobs[i] = (job_t){.task = {.cb = run_job}, .wg = &wg, .runs = 0U};
		assert(thread_pool_submit(tp, &jobs[i].task) == THREAD_POOL_ERR_OK);
	}

	// The pool keeps running, the wait group says when this batch is finished.
	wait_group_wait(&wg);
	for (size_t i = 0U; i < TASKS; i++) {
		assert(jobs[i].runs == 1U);
	}

	thread_pool_destroy(tp, true);
	wait_group_destroy(&wg, false);

	printf("PASS\n");
}

static void parallel_ops(void) {
	barrier_t barriers[WORKERS];
	atomic_size_t arrived;
	thread_pool_t tp;

	printf("[HEADERPHANT] (threadpool): %u tasks running at the same time on %u workers...", WORKERS, WORKERS);

	atomic_init(&arrived, 0U);

	thread_pool_pinit(&tp, WORKERS);
	assert(tp.err == THREAD_POOL_ERR_OK);

	for (size_t i = 0U; i < WORKERS; i++) {
		barriers[i] = (barrier_t){.task = {.cb = run_barrier}, .arrived = &arrived};
		atomic_init(&barriers[i].missed, false);
		assert(thread_pool_submit(&tp, &barriers[i].task) == THREAD_POOL_ERR_OK);
	}

	thread_pool_stop(&tp);

	// Fewer real workers than tasks would leave someone waiting at the barrier alone.
	assert(atomic_load(&arrived) == WORKERS);
	for (size_t i = 0U; i < WORKERS; i++) {
		assert(!atomic_load(&barriers[i].missed));
	}

	thread_pool_destroy(&tp, false);

	printf("PASS\n");
}

static void stop_ops(void) {
	ordered_t tasks[QUEUED];
	ordered_t late;
	blocker_t blocker;
	atomic_bool release;
	size_t order[QUEUED];
	size_t next = 0U;
	thread_pool_t tp;

	printf("[HEADERPHANT] (threadpool): Stopping runs every queued task, in order, then refuses more...");

	atomic_init(&release, false);

	thread_pool_pinit(&tp, 1U);
	assert(tp.err == THREAD_POOL_ERR_OK);

	// Keep the only worker busy so the next tasks pile up in the queue.
	blocker = (blocker_t){.task = {.cb = run_blocker}, .release = &release};
	atomic_init(&blocker.timed_out, false);
	assert(thread_pool_submit(&tp, &blocker.task) == THREAD_POOL_ERR_OK);

	for (size_t i = 0U; i < QUEUED; i++) {
		tasks[i] = (ordered_t){.task = {.cb = run_ordered}, .id = i, .order = order, .next = &next};
		assert(thread_pool_submit(&tp, &tasks[i].task) == THREAD_POOL_ERR_OK);
	}

	atomic_store(&release, true);
	thread_pool_stop(&tp);

	assert(!atomic_load(&blocker.timed_out));
	assert(next == QUEUED);
	for (size_t i = 0U; i < QUEUED; i++) {
		assert(order[i] == i);
	}

	late = (ordered_t){.task = {.cb = run_ordered}, .id = QUEUED, .order = order, .next = &next};
	assert(thread_pool_submit(&tp, &late.task) == THREAD_POOL_ERR_CLOSED);

	late.task.cb = NULL;
	assert(thread_pool_submit(&tp, &late.task) == THREAD_POOL_ERR_IVARG);
	assert(thread_pool_submit(&tp, NULL) == THREAD_POOL_ERR_IVARG);
	assert(thread_pool_submit(NULL, &tasks[0].task) == THREAD_POOL_ERR_IVARG);
	assert(next == QUEUED);

	thread_pool_destroy(&tp, false);

	printf("PASS\n");
}

static void nested_ops(void) {
	static node_t nodes[(1U << (DEPTH + 1U)) - 1U];
	const size_t total = sizeof(nodes) / sizeof(nodes[0]);
	wait_group_t wg;
	tree_t tree;

	printf("[HEADERPHANT] (threadpool): Tasks submitting tasks, %zu in total...", total);

	wait_group_pinit(&wg);
	assert(wg.err == WAIT_GROUP_ERR_OK);

	thread_pool_t *const tp = thread_pool_init(WORKERS);
	assert(tp != NULL && tp->err == THREAD_POOL_ERR_OK);

	tree = (tree_t){.tp = tp, .wg = &wg, .nodes = nodes};
	atomic_init(&tree.used, 0U);
	atomic_init(&tree.failed, false);

	spawn_node(&tree, 0U);
	wait_group_wait(&wg);

	assert(!atomic_load(&tree.failed));
	assert(atomic_load(&tree.used) == total);

	thread_pool_destroy(tp, true);
	wait_group_destroy(&wg, false);

	printf("PASS\n");
}

int main(void) {
	// A pool can hang in many places (stop, wait, join), so kill the test instead of waiting forever.
	alarm(WATCHDOG_SECONDS);

	callback_ops();
	pinit_ops();
	run_ops();
	parallel_ops();
	stop_ops();
	nested_ops();
	return 0;
}
