#include <stdlib.h>
#include <string.h>

#include "bench.h"
#include "mpmcqueue.h"
#include "thread.h"

typedef struct {
	mpmc_queue_t *mpmcq;
	const uint64_t *values;
	size_t count;
} producer_t;

static void *bench_produce(void *const arg) {
	producer_t *const p = (producer_t *)arg;

	for (size_t i = 0U; i < p->count; i++) {
		if (mpmc_queue_push(p->mpmcq, &p->values[i]) != MPMC_QUEUE_ERR_OK) {
			return arg;
		}
	}

	mpmc_queue_close(p->mpmcq);
	return NULL;
}

static bool bench_push_pop(mpmc_queue_t *const mpmcq, const uint64_t *const values, uint64_t *const out,
	const size_t count, uint64_t *const elapsed) {
	const uint64_t start = bench_start();

	for (size_t i = 0U; i < count; i++) {
		if (mpmc_queue_push(mpmcq, &values[i]) != MPMC_QUEUE_ERR_OK) {
			return false;
		}
	}

	for (size_t i = 0U; i < count; i++) {
		if (mpmc_queue_pop(mpmcq, &out[i]) != MPMC_QUEUE_ERR_OK) {
			return false;
		}
	}

	*elapsed += bench_elapsed(start);
	return true;
}

static bool bench_handoff(mpmc_queue_t *const mpmcq, const uint64_t *const values, uint64_t *const out,
	const size_t count, uint64_t *const elapsed) {
	producer_t p = {.mpmcq = mpmcq, .values = values, .count = count};
	thread_t t;
	uint64_t value;
	void *ret = NULL;
	size_t n = 0U;

	const uint64_t start = bench_start();

	thread_pinit(&t, bench_produce, &p);
	if (t.err != THREAD_ERR_OK) {
		return false;
	}

	while (mpmc_queue_pop(mpmcq, &value) == MPMC_QUEUE_ERR_OK) {
		if (n < count) {
			out[n] = value;
		}
		n++;
	}

	thread_join(&t, &ret);

	*elapsed += bench_elapsed(start);
	return t.err == THREAD_ERR_OK && ret == NULL && n == count;
}

bool bench_run(const char *const op, const size_t count, const size_t capacity,
	uint64_t *const elapsed, uint64_t *const checksum) {
	bool ret = false, ok;

	const bool handoff = strcmp(op, "handoff") == 0;

	uint64_t *const values = (uint64_t *)calloc(count, sizeof(*values));
	uint64_t *const out = (uint64_t *)calloc(count, sizeof(*out));

	mpmc_queue_t *const mpmcq = mpmc_queue_init(sizeof(*values), capacity);

	if (values == NULL || out == NULL || mpmcq == NULL || mpmcq->err != MPMC_QUEUE_ERR_OK) {
		goto MPMC_QUEUE_BENCH_TEARDOWN;
	}

	if (!handoff && strcmp(op, "push_pop") != 0) {
		goto MPMC_QUEUE_BENCH_TEARDOWN;
	}

	for (size_t i = 0U; i < count; i++) {
		values[i] = (uint64_t)i + 1U;
	}

	bench_zero(out, count * sizeof(*out));

	// # ONE THREAD DOING BOTH ENDS OR A PRODUCER THREAD HANDING VALUES TO THIS ONE #

	if (handoff) {
		ok = bench_handoff(mpmcq, values, out, count, elapsed);
	} else {
		ok = bench_push_pop(mpmcq, values, out, count, elapsed);
	}

	if (!ok) {
		goto MPMC_QUEUE_BENCH_TEARDOWN;
	}

	// # FIFO ORDER WITH A SINGLE PRODUCER #

	for (size_t i = 0U; i < count; i++) {
		if (out[i] != values[i]) {
			goto MPMC_QUEUE_BENCH_TEARDOWN;
		}

		*checksum += out[i];
	}

	ret = true;

MPMC_QUEUE_BENCH_TEARDOWN:
	mpmc_queue_destroy(mpmcq, true);
	free(out);
	free(values);
	return ret;
}
