#undef NDEBUG // Keep test assertions enabled in every build.
#include <assert.h>
#include <stdatomic.h>
#include <stdbool.h>
#include <stdio.h>
#include <string.h>

#include "condvar.h"
#include "mutex.h"
#include "thread.h"

#define WORKERS 8U
#define ROUNDS 2000U
#define PATIENCE 100000U

typedef struct {
	mutex_t m;
	condvar_t cv;
	bool ready;
	size_t waiting;
	size_t expected;
	atomic_bool all_waiting;
	atomic_size_t woken;
} gate_t;

typedef struct {
	mutex_t m;
	condvar_t cv;
	size_t turn;
	atomic_bool out_of_turn;
} table_t;

static void *wait_gate(void *const arg) {
	gate_t *const g = (gate_t *)arg;

	mutex_lock(&g->m);
	g->waiting++;
	while (!g->ready) {
		condvar_wait(&g->cv, &g->m);
	}
	mutex_unlock(&g->m);

	atomic_fetch_add(&g->woken, 1U);
	return NULL;
}

static void *probe_waiting(void *const arg) {
	gate_t *const g = (gate_t *)arg;

	for (size_t i = 0U; i < PATIENCE; i++) {
		mutex_lock(&g->m);
		const size_t waiting = g->waiting;
		mutex_unlock(&g->m);

		if (waiting == g->expected) {
			atomic_store(&g->all_waiting, true);
			return NULL;
		}
		thread_yield();
	}

	return NULL;
}

// Every waiter has to be asleep in condvar_wait before the gate opens.
static void wait_until_waiting(gate_t *const g, const size_t count) {
	thread_t prober;

	g->expected = count;
	atomic_store(&g->all_waiting, false);

	thread_pinit(&prober, probe_waiting, g);
	assert(prober.err == THREAD_ERR_OK);

	for (size_t i = 0U; i < PATIENCE && !atomic_load(&g->all_waiting); i++) {
		thread_yield();
	}

	// The prober only gets the mutex if condvar_wait released it.
	assert(atomic_load(&g->all_waiting) && "waiters never released the mutex in condvar_wait");

	thread_destroy(&prober, false);
}

// Fails the test instead of hanging in thread_join if a wakeup gets lost.
static void wait_until_woken(gate_t *const g, const size_t count) {
	for (size_t i = 0U; i < PATIENCE && atomic_load(&g->woken) < count; i++) {
		thread_yield();
	}
	assert(atomic_load(&g->woken) == count);
}

static void gate_pinit(gate_t *const g) {
	mutex_pinit(&g->m);
	assert(g->m.err == MUTEX_ERR_OK);
	condvar_pinit(&g->cv);
	assert(g->cv.err == CONDVAR_ERR_OK);

	g->ready = false;
	g->waiting = 0U;
	g->expected = 0U;
	atomic_init(&g->all_waiting, false);
	atomic_init(&g->woken, 0U);
}

static void gate_destroy(gate_t *const g) {
	condvar_destroy(&g->cv, false);
	mutex_destroy(&g->m, false);
}

static void *play(void *const arg) {
	table_t *const t = (table_t *)arg;

	mutex_lock(&t->m);
	for (size_t i = 0U; i < ROUNDS; i++) {
		while (t->turn % 2U == 0U) {
			condvar_wait(&t->cv, &t->m);
		}
		if (t->turn != 2U * i + 1U) {
			atomic_store(&t->out_of_turn, true);
		}
		t->turn++;
		condvar_notify_one(&t->cv);
	}
	mutex_unlock(&t->m);

	return NULL;
}

static void pinit_ops(void) {
	condvar_t cv;

	printf("[HEADERPHANT] (condvar): Checking zeroed objects and in-place initialization...");

	condvar_destroy(NULL, false);
	condvar_destroy(NULL, true);

	memset(&cv, 0, sizeof(cv));
	condvar_destroy(&cv, false);
	condvar_destroy(&cv, false);

	condvar_pinit(&cv);
	assert(cv.err == CONDVAR_ERR_OK);
	condvar_destroy(&cv, false);
	condvar_destroy(&cv, false);

	// Reset objects can be initialized again.
	condvar_pinit(&cv);
	assert(cv.err == CONDVAR_ERR_OK);
	condvar_destroy(&cv, false);

	printf("PASS\n");
}

static void init_ops(void) {
	printf("[HEADERPHANT] (condvar): Allocating, notifying nobody and freeing a condition variable...");

	condvar_t *const cv = condvar_init();
	assert(cv != NULL && cv->err == CONDVAR_ERR_OK);

	// Notifying with no waiters does nothing and must not block.
	condvar_notify_one(cv);
	condvar_notify_all(cv);

	condvar_destroy(cv, true);

	printf("PASS\n");
}

static void wait_ops(void) {
	gate_t g;
	thread_t t;

	printf("[HEADERPHANT] (condvar): Waiting releases the mutex and sleeps until notified...");

	gate_pinit(&g);

	thread_pinit(&t, wait_gate, &g);
	assert(t.err == THREAD_ERR_OK);

	wait_until_waiting(&g, 1U);

	// Give the waiter plenty of chances to wake up without a notify.
	for (size_t i = 0U; i < 1000U; i++) {
		thread_yield();
	}
	assert(atomic_load(&g.woken) == 0U);

	mutex_lock(&g.m);
	g.ready = true;
	condvar_notify_one(&g.cv);
	mutex_unlock(&g.m);

	wait_until_woken(&g, 1U);

	thread_join(&t, NULL);
	assert(t.err == THREAD_ERR_OK);

	thread_destroy(&t, false);
	gate_destroy(&g);

	printf("PASS\n");
}

static void notify_all_ops(void) {
	gate_t g;
	thread_t workers[WORKERS];

	printf("[HEADERPHANT] (condvar): One notify_all wakes %u waiting threads...", WORKERS);

	gate_pinit(&g);

	for (size_t i = 0U; i < WORKERS; i++) {
		thread_pinit(&workers[i], wait_gate, &g);
		assert(workers[i].err == THREAD_ERR_OK);
	}

	wait_until_waiting(&g, WORKERS);

	mutex_lock(&g.m);
	g.ready = true;
	condvar_notify_all(&g.cv);
	mutex_unlock(&g.m);

	wait_until_woken(&g, WORKERS);

	for (size_t i = 0U; i < WORKERS; i++) {
		thread_destroy(&workers[i], false);
	}
	gate_destroy(&g);

	printf("PASS\n");
}

static void ping_pong_ops(void) {
	table_t t = {.turn = 0U};
	thread_t other;

	printf("[HEADERPHANT] (condvar): Two threads taking %u turns each with notify_one...", ROUNDS);

	atomic_init(&t.out_of_turn, false);

	mutex_pinit(&t.m);
	assert(t.m.err == MUTEX_ERR_OK);
	condvar_pinit(&t.cv);
	assert(t.cv.err == CONDVAR_ERR_OK);

	thread_pinit(&other, play, &t);
	assert(other.err == THREAD_ERR_OK);

	// This thread takes the even turns and the other one the odd turns.
	mutex_lock(&t.m);
	for (size_t i = 0U; i < ROUNDS; i++) {
		if (t.turn != 2U * i) {
			atomic_store(&t.out_of_turn, true);
		}
		t.turn++;
		condvar_notify_one(&t.cv);

		while (t.turn % 2U == 1U) {
			condvar_wait(&t.cv, &t.m);
		}
	}
	mutex_unlock(&t.m);

	thread_destroy(&other, false);

	assert(!atomic_load(&t.out_of_turn));
	assert(t.turn == 2U * ROUNDS);

	condvar_destroy(&t.cv, false);
	mutex_destroy(&t.m, false);

	printf("PASS\n");
}

int main(void) {
	pinit_ops();
	init_ops();
	wait_ops();
	notify_all_ops();
	ping_pong_ops();
	return 0;
}
