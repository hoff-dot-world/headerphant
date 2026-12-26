#undef NDEBUG // Keep test assertions enabled in every build.
#include <assert.h>
#include <stdatomic.h>
#include <stdbool.h>
#include <stdint.h>
#include <stdio.h>
#include <string.h>

#include "mpmcqueue.h"
#include "thread.h"

#define PRODUCERS 4U
#define CONSUMERS 4U
#define WAITERS 8U
#define ROUNDS 2000U
#define PATIENCE 100000U

typedef struct {
	mpmc_queue_t *mpmcq;
	size_t value;
	atomic_bool done;
	mpmc_queue_err_e ret;
} consumer_t;

typedef struct {
	mpmc_queue_t *mpmcq;
	size_t id;
} producer_t;

typedef struct {
	mpmc_queue_t *mpmcq;
	atomic_uint *seen;
	atomic_bool out_of_order;
} drainer_t;

static void *pop_once(void *const arg) {
	consumer_t *const c = (consumer_t *)arg;

	c->ret = mpmc_queue_pop(c->mpmcq, &c->value);
	atomic_store(&c->done, true);
	return NULL;
}

static void *produce(void *const arg) {
	producer_t *const p = (producer_t *)arg;

	for (size_t i = 0U; i < ROUNDS; i++) {
		const size_t value = p->id * ROUNDS + i;
		if (mpmc_queue_push(p->mpmcq, &value) != MPMC_QUEUE_ERR_OK) {
			return (void *)p;
		}
	}

	return NULL;
}

static void *drain(void *const arg) {
	drainer_t *const d = (drainer_t *)arg;
	size_t last[PRODUCERS];
	size_t value;

	for (size_t i = 0U; i < PRODUCERS; i++) {
		last[i] = SIZE_MAX;
	}

	while (mpmc_queue_pop(d->mpmcq, &value) == MPMC_QUEUE_ERR_OK) {
		const size_t id = value / ROUNDS;
		const size_t i = value % ROUNDS;

		// Each producer's values come out in the order it pushed them.
		if (last[id] != SIZE_MAX && i <= last[id]) {
			atomic_store(&d->out_of_order, true);
		}
		last[id] = i;

		atomic_fetch_add(&d->seen[value], 1U);
	}

	return NULL;
}

// Fails the test instead of hanging in thread_join if a consumer never wakes up.
static void wait_until_done(consumer_t *const consumers, const size_t count) {
	for (size_t i = 0U; i < count; i++) {
		for (size_t j = 0U; j < PATIENCE && !atomic_load(&consumers[i].done); j++) {
			thread_yield();
		}
		assert(atomic_load(&consumers[i].done));
	}
}

static void pinit_ops(void) {
	mpmc_queue_t mpmcq;

	printf("[HEADERPHANT] (mpmcqueue): Checking invalid sizes, zeroed objects and in-place initialization...");

	mpmc_queue_destroy(NULL, false);
	mpmc_queue_destroy(NULL, true);

	memset(&mpmcq, 0, sizeof(mpmcq));
	mpmc_queue_destroy(&mpmcq, false);
	mpmc_queue_destroy(&mpmcq, false);

	mpmc_queue_pinit(&mpmcq, 0U, 4U);
	assert(mpmcq.err == MPMC_QUEUE_ERR_IVARG);
	mpmc_queue_destroy(&mpmcq, false);

	mpmc_queue_pinit(&mpmcq, sizeof(size_t), 0U);
	assert(mpmcq.err == MPMC_QUEUE_ERR_IVARG);
	mpmc_queue_destroy(&mpmcq, false);

	mpmc_queue_pinit(&mpmcq, sizeof(size_t), SIZE_MAX / sizeof(size_t) + 1U);
	assert(mpmcq.err == MPMC_QUEUE_ERR_IVARG);
	mpmc_queue_destroy(&mpmcq, false);

	mpmc_queue_pinit(&mpmcq, sizeof(size_t), 4U);
	assert(mpmcq.err == MPMC_QUEUE_ERR_OK);
	assert(mpmcq.m.err == MUTEX_ERR_OK && mpmcq.cv.err == CONDVAR_ERR_OK);
	mpmc_queue_destroy(&mpmcq, false);
	mpmc_queue_destroy(&mpmcq, false);

	// Reset objects can be initialized again.
	mpmc_queue_pinit(&mpmcq, sizeof(size_t), 4U);
	assert(mpmcq.err == MPMC_QUEUE_ERR_OK);
	mpmc_queue_destroy(&mpmcq, false);

	printf("PASS\n");
}

static void order_ops(void) {
	const size_t capacity = 2U;
	const size_t count = 100U;
	size_t value = SIZE_MAX;

	printf("[HEADERPHANT] (mpmcqueue): Growing past the initial capacity and popping in order...");

	mpmc_queue_t *const mpmcq = mpmc_queue_init(sizeof(size_t), capacity);
	assert(mpmcq != NULL && mpmcq->err == MPMC_QUEUE_ERR_OK);

	assert(mpmc_queue_try_pop(mpmcq, &value) == MPMC_QUEUE_ERR_EMPTY && value == SIZE_MAX);

	for (size_t i = 0U; i < count; i++) {
		assert(mpmc_queue_push(mpmcq, &i) == MPMC_QUEUE_ERR_OK);
	}
	for (size_t i = 0U; i < count / 2U; i++) {
		assert(mpmc_queue_pop(mpmcq, &value) == MPMC_QUEUE_ERR_OK && value == i);
	}
	for (size_t i = count / 2U; i < count; i++) {
		assert(mpmc_queue_try_pop(mpmcq, &value) == MPMC_QUEUE_ERR_OK && value == i);
	}
	assert(mpmc_queue_try_pop(mpmcq, &value) == MPMC_QUEUE_ERR_EMPTY);

	assert(mpmc_queue_push(NULL, &value) == MPMC_QUEUE_ERR_IVARG);
	assert(mpmc_queue_push(mpmcq, NULL) == MPMC_QUEUE_ERR_IVARG);
	assert(mpmc_queue_pop(mpmcq, NULL) == MPMC_QUEUE_ERR_IVARG);
	assert(mpmc_queue_try_pop(NULL, &value) == MPMC_QUEUE_ERR_IVARG);

	// Destroying a queue with unread elements must not leak.
	for (size_t i = 0U; i < count; i++) {
		assert(mpmc_queue_push(mpmcq, &i) == MPMC_QUEUE_ERR_OK);
	}
	mpmc_queue_destroy(mpmcq, true);

	printf("PASS\n");
}

static void close_ops(void) {
	const size_t count = 3U;
	size_t value = SIZE_MAX;

	printf("[HEADERPHANT] (mpmcqueue): Closing refuses pushes but still hands out what is left...");

	mpmc_queue_t *const mpmcq = mpmc_queue_init(sizeof(size_t), count);
	assert(mpmcq != NULL && mpmcq->err == MPMC_QUEUE_ERR_OK);

	for (size_t i = 0U; i < count; i++) {
		assert(mpmc_queue_push(mpmcq, &i) == MPMC_QUEUE_ERR_OK);
	}

	mpmc_queue_close(mpmcq);
	mpmc_queue_close(mpmcq);

	assert(mpmc_queue_push(mpmcq, &value) == MPMC_QUEUE_ERR_CLOSED);

	assert(mpmc_queue_try_pop(mpmcq, &value) == MPMC_QUEUE_ERR_OK && value == 0U);
	for (size_t i = 1U; i < count; i++) {
		assert(mpmc_queue_pop(mpmcq, &value) == MPMC_QUEUE_ERR_OK && value == i);
	}

	value = SIZE_MAX;
	assert(mpmc_queue_pop(mpmcq, &value) == MPMC_QUEUE_ERR_CLOSED && value == SIZE_MAX);
	assert(mpmc_queue_try_pop(mpmcq, &value) == MPMC_QUEUE_ERR_CLOSED && value == SIZE_MAX);

	mpmc_queue_destroy(mpmcq, true);

	printf("PASS\n");
}

static void blocking_ops(void) {
	const size_t expected = 42U;
	mpmc_queue_t mpmcq;
	thread_t t;
	consumer_t c = {.mpmcq = &mpmcq, .value = SIZE_MAX};

	printf("[HEADERPHANT] (mpmcqueue): Popping an empty queue sleeps until a push...");

	atomic_init(&c.done, false);

	mpmc_queue_pinit(&mpmcq, sizeof(size_t), 4U);
	assert(mpmcq.err == MPMC_QUEUE_ERR_OK);

	thread_pinit(&t, pop_once, &c);
	assert(t.err == THREAD_ERR_OK);

	// Give the consumer plenty of chances to return from an empty queue.
	for (size_t i = 0U; i < 1000U; i++) {
		thread_yield();
	}
	assert(!atomic_load(&c.done));

	assert(mpmc_queue_push(&mpmcq, &expected) == MPMC_QUEUE_ERR_OK);

	wait_until_done(&c, 1U);

	thread_destroy(&t, false);
	assert(c.ret == MPMC_QUEUE_ERR_OK && c.value == expected);

	mpmc_queue_destroy(&mpmcq, false);

	printf("PASS\n");
}

static void close_wakes_ops(void) {
	mpmc_queue_t mpmcq;
	thread_t workers[WAITERS];
	consumer_t consumers[WAITERS];

	printf("[HEADERPHANT] (mpmcqueue): Closing wakes %u consumers sleeping on an empty queue...", WAITERS);

	mpmc_queue_pinit(&mpmcq, sizeof(size_t), 4U);
	assert(mpmcq.err == MPMC_QUEUE_ERR_OK);

	for (size_t i = 0U; i < WAITERS; i++) {
		consumers[i] = (consumer_t){.mpmcq = &mpmcq, .value = SIZE_MAX};
		atomic_init(&consumers[i].done, false);

		thread_pinit(&workers[i], pop_once, &consumers[i]);
		assert(workers[i].err == THREAD_ERR_OK);
	}

	for (size_t i = 0U; i < 1000U; i++) {
		thread_yield();
	}

	mpmc_queue_close(&mpmcq);

	wait_until_done(consumers, WAITERS);

	for (size_t i = 0U; i < WAITERS; i++) {
		thread_destroy(&workers[i], false);
		assert(consumers[i].ret == MPMC_QUEUE_ERR_CLOSED && consumers[i].value == SIZE_MAX);
	}

	mpmc_queue_destroy(&mpmcq, false);

	printf("PASS\n");
}

static void contention_ops(void) {
	thread_t producers[PRODUCERS];
	thread_t consumers[CONSUMERS];
	producer_t p[PRODUCERS];
	drainer_t d[CONSUMERS];
	atomic_uint seen[PRODUCERS * ROUNDS];
	void *ret;

	printf("[HEADERPHANT] (mpmcqueue): %u producers and %u consumers moving %u values...", PRODUCERS,
		CONSUMERS, PRODUCERS * ROUNDS);

	for (size_t i = 0U; i < PRODUCERS * ROUNDS; i++) {
		atomic_init(&seen[i], 0U);
	}

	// Start small so the queue has to grow while everyone hammers it.
	mpmc_queue_t *const mpmcq = mpmc_queue_init(sizeof(size_t), 2U);
	assert(mpmcq != NULL && mpmcq->err == MPMC_QUEUE_ERR_OK);

	for (size_t i = 0U; i < CONSUMERS; i++) {
		d[i] = (drainer_t){.mpmcq = mpmcq, .seen = seen};
		atomic_init(&d[i].out_of_order, false);

		thread_pinit(&consumers[i], drain, &d[i]);
		assert(consumers[i].err == THREAD_ERR_OK);
	}
	for (size_t i = 0U; i < PRODUCERS; i++) {
		p[i] = (producer_t){.mpmcq = mpmcq, .id = i};

		thread_pinit(&producers[i], produce, &p[i]);
		assert(producers[i].err == THREAD_ERR_OK);
	}

	for (size_t i = 0U; i < PRODUCERS; i++) {
		thread_join(&producers[i], &ret);
		assert(producers[i].err == THREAD_ERR_OK && ret == NULL);
		thread_destroy(&producers[i], false);
	}

	// Consumers only stop once the queue is closed and drained.
	mpmc_queue_close(mpmcq);

	for (size_t i = 0U; i < CONSUMERS; i++) {
		thread_destroy(&consumers[i], false);
		assert(!atomic_load(&d[i].out_of_order));
	}

	for (size_t i = 0U; i < PRODUCERS * ROUNDS; i++) {
		assert(atomic_load(&seen[i]) == 1U);
	}

	mpmc_queue_destroy(mpmcq, true);

	printf("PASS\n");
}

int main(void) {
	pinit_ops();
	order_ops();
	close_ops();
	blocking_ops();
	close_wakes_ops();
	contention_ops();
	return 0;
}
