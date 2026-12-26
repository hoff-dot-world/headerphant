#undef NDEBUG // Keep test assertions enabled in every build.
#include <assert.h>
#include <stdatomic.h>
#include <stdbool.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "thread.h"

#define WORKERS 8U

static void *echo(void *const arg) {
	return arg;
}

static void *square(void *const arg) {
	size_t *const slot = (size_t *)arg;
	*slot *= *slot;
	return NULL;
}

// Spin until the main thread opens the gate, then report back.
typedef struct {
	atomic_bool open;
	atomic_bool done;
} gate_t;

static void *wait_gate(void *const arg) {
	gate_t *const gate = (gate_t *)arg;
	while (!atomic_load(&gate->open)) {
		thread_yield();
	}
	atomic_store(&gate->done, true);
	return NULL;
}

static void callback_ops(void) {
	thread_callback_t cb = echo;
	int marker = 0;

	printf("[HEADERPHANT] (thread): Calling a callback directly...");

	assert(cb(&marker) == &marker);

	printf("PASS\n");
}

static void pinit_ops(void) {
	thread_t t;
	void *ret = NULL;
	int marker = 0;

	// # INVALID ARGUMENTS AND ZEROED OBJECTS #

	printf("[HEADERPHANT] (thread): Checking invalid arguments and zeroed objects...");

	thread_destroy(NULL, false);
	thread_destroy(NULL, true);

	memset(&t, 0, sizeof(t));
	thread_destroy(&t, false);
	thread_destroy(&t, false);

	thread_pinit(&t, NULL, &marker);
	assert(t.err == THREAD_ERR_IVARG);
	thread_join(&t, &ret);
	assert(t.err == THREAD_ERR_IVARG && ret == NULL);
	thread_detach(&t);
	assert(t.err == THREAD_ERR_IVARG);
	thread_destroy(&t, false);

	printf("PASS\n");

	// # RETURN VALUE THROUGH JOIN #

	printf("[HEADERPHANT] (thread): Joining a thread and collecting its result...");

	thread_pinit(&t, echo, &marker);
	assert(t.err == THREAD_ERR_OK);
	thread_join(&t, &ret);
	assert(t.err == THREAD_ERR_OK && ret == &marker);

	thread_join(&t, &ret);
	assert(t.err == THREAD_ERR_IVARG);
	thread_detach(&t);
	assert(t.err == THREAD_ERR_IVARG);
	thread_destroy(&t, false);

	thread_pinit(&t, echo, &marker);
	assert(t.err == THREAD_ERR_OK);
	thread_join(&t, NULL);
	assert(t.err == THREAD_ERR_OK);
	thread_destroy(&t, false);

	printf("PASS\n");
}

static void init_ops(void) {
	int marker = 0;
	void *ret = NULL;

	printf("[HEADERPHANT] (thread): Allocating, joining and freeing a thread object...");

	thread_t *const t = thread_init(echo, &marker);
	assert(t != NULL && t->err == THREAD_ERR_OK);
	thread_join(t, &ret);
	assert(t->err == THREAD_ERR_OK && ret == &marker);
	thread_destroy(t, true);

	thread_t *const bad = thread_init(NULL, &marker);
	assert(bad != NULL && bad->err == THREAD_ERR_IVARG);
	thread_destroy(bad, true);

	printf("PASS\n");
}

static void lifetime_ops(void) {
	thread_t t;
	static gate_t gate; // Outlives this frame, since the detached thread touches it last.

	// # DESTROY JOINS A RUNNING THREAD #

	printf("[HEADERPHANT] (thread): Destroying a running thread waits for it...");

	atomic_init(&gate.open, false);
	atomic_init(&gate.done, false);

	thread_pinit(&t, wait_gate, &gate);
	assert(t.err == THREAD_ERR_OK);
	assert(!atomic_load(&gate.done));
	atomic_store(&gate.open, true);
	thread_destroy(&t, false);
	assert(atomic_load(&gate.done));

	// Reset objects can be started again.
	thread_pinit(&t, echo, NULL);
	assert(t.err == THREAD_ERR_OK);
	thread_destroy(&t, false);

	printf("PASS\n");

	// # DETACHED THREADS RUN ON THEIR OWN #

	printf("[HEADERPHANT] (thread): Detaching a thread and letting it finish alone...");

	atomic_store(&gate.open, false);
	atomic_store(&gate.done, false);

	thread_pinit(&t, wait_gate, &gate);
	assert(t.err == THREAD_ERR_OK);
	thread_detach(&t);
	assert(t.err == THREAD_ERR_OK);
	thread_join(&t, NULL);
	assert(t.err == THREAD_ERR_IVARG);

	// Destroying a detached thread must not wait for it, or this hangs.
	thread_destroy(&t, false);

	atomic_store(&gate.open, true);
	while (!atomic_load(&gate.done)) {
		thread_yield();
	}

	printf("PASS\n");
}

static void many_ops(void) {
	thread_t workers[WORKERS];
	size_t slots[WORKERS];

	printf("[HEADERPHANT] (thread): Running %u threads on separate data...", WORKERS);

	for (size_t i = 0U; i < WORKERS; i++) {
		slots[i] = i + 1U;
		thread_pinit(&workers[i], square, &slots[i]);
		assert(workers[i].err == THREAD_ERR_OK);
	}
	for (size_t i = 0U; i < WORKERS; i++) {
		thread_join(&workers[i], NULL);
		assert(workers[i].err == THREAD_ERR_OK);
		thread_destroy(&workers[i], false);
	}
	for (size_t i = 0U; i < WORKERS; i++) {
		assert(slots[i] == (i + 1U) * (i + 1U));
	}

	printf("PASS\n");
}

static void misc_ops(void) {
	printf("[HEADERPHANT] (thread): Counting CPUs and yielding...");

	assert(thread_cpu_count() >= 1U);
	thread_yield();

	printf("PASS\n");
}

int main(void) {
	callback_ops();
	pinit_ops();
	init_ops();
	lifetime_ops();
	many_ops();
	misc_ops();
	return 0;
}
