#undef NDEBUG // Keep test assertions enabled in every build.
#include <assert.h>
#include <stdatomic.h>
#include <stdbool.h>
#include <stdio.h>
#include <string.h>

#include "mutex.h"
#include "thread.h"

#define WORKERS 8U
#define ROUNDS 2000U

typedef struct {
	mutex_t *m;
	size_t counter;
	atomic_size_t inside;
	atomic_bool overlap;
} shared_t;

typedef struct {
	mutex_t *m;
	atomic_bool entered;
} waiter_t;

static void *lock_once(void *const arg) {
	waiter_t *const w = (waiter_t *)arg;

	mutex_lock(w->m);
	atomic_store(&w->entered, true);
	mutex_unlock(w->m);
	return NULL;
}

static void *hammer(void *const arg) {
	shared_t *const s = (shared_t *)arg;

	for (size_t i = 0U; i < ROUNDS; i++) {
		mutex_lock(s->m);

		if (atomic_fetch_add(&s->inside, 1U) != 0U) {
			atomic_store(&s->overlap, true);
		}

		// A non-atomic read-modify-write that loses updates without the lock.
		const size_t seen = s->counter;
		if (i % 64U == 0U) {
			thread_yield();
		}
		s->counter = seen + 1U;

		atomic_fetch_sub(&s->inside, 1U);
		mutex_unlock(s->m);
	}

	return NULL;
}

static void pinit_ops(void) {
	mutex_t m;

	printf("[HEADERPHANT] (mutex): Checking zeroed objects and in-place initialization...");

	mutex_destroy(NULL, false);
	mutex_destroy(NULL, true);

	memset(&m, 0, sizeof(m));
	mutex_destroy(&m, false);
	mutex_destroy(&m, false);

	mutex_pinit(&m);
	assert(m.err == MUTEX_ERR_OK);
	mutex_lock(&m);
	mutex_unlock(&m);
	mutex_destroy(&m, false);
	mutex_destroy(&m, false);

	// Reset objects can be initialized again.
	mutex_pinit(&m);
	assert(m.err == MUTEX_ERR_OK);
	mutex_destroy(&m, false);

	printf("PASS\n");
}

static void init_ops(void) {
	printf("[HEADERPHANT] (mutex): Allocating, locking and freeing a mutex...");

	mutex_t *const m = mutex_init();
	assert(m != NULL && m->err == MUTEX_ERR_OK);
	mutex_lock(m);
	mutex_unlock(m);
	mutex_destroy(m, true);

	printf("PASS\n");
}

static void blocking_ops(void) {
	mutex_t m;
	thread_t t;
	waiter_t w = {.m = &m};

	printf("[HEADERPHANT] (mutex): Holding a mutex keeps another thread waiting...");

	atomic_init(&w.entered, false);

	mutex_pinit(&m);
	assert(m.err == MUTEX_ERR_OK);

	mutex_lock(&m);

	thread_pinit(&t, lock_once, &w);
	assert(t.err == THREAD_ERR_OK);

	// Give the other thread plenty of chances to sneak past the lock.
	for (size_t i = 0U; i < 1000U; i++) {
		thread_yield();
	}
	assert(!atomic_load(&w.entered));

	mutex_unlock(&m);

	thread_join(&t, NULL);
	assert(t.err == THREAD_ERR_OK);
	assert(atomic_load(&w.entered));

	thread_destroy(&t, false);
	mutex_destroy(&m, false);

	printf("PASS\n");
}

static void contention_ops(void) {
	thread_t workers[WORKERS];
	shared_t s = {.counter = 0U};

	printf("[HEADERPHANT] (mutex): %u threads incrementing one counter %u times each...", WORKERS, ROUNDS);

	atomic_init(&s.inside, 0U);
	atomic_init(&s.overlap, false);

	s.m = mutex_init();
	assert(s.m != NULL && s.m->err == MUTEX_ERR_OK);

	for (size_t i = 0U; i < WORKERS; i++) {
		thread_pinit(&workers[i], hammer, &s);
		assert(workers[i].err == THREAD_ERR_OK);
	}
	for (size_t i = 0U; i < WORKERS; i++) {
		thread_destroy(&workers[i], false);
	}

	assert(!atomic_load(&s.overlap));
	assert(s.counter == (size_t)WORKERS * ROUNDS);

	mutex_destroy(s.m, true);

	printf("PASS\n");
}

int main(void) {
	pinit_ops();
	init_ops();
	blocking_ops();
	contention_ops();
	return 0;
}
