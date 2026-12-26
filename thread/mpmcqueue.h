/**
 * @file mpmcqueue.h
 * @author you
 * @brief Multi-producer multi-consumer queue exercise.
 * @req (any dsa) mutex.h condvar.h
 *
 * Multi-producer multi-consumer queue is a data structure which allows passing data between threads safely.
 * It's one of the important building blocks for any kind of scheduling system (if it ever wants to support unbounded
 * amount of requests). Some variant of such a data structure could be seen in:
 * - thread pools (which we will implement next)
 * - allocators
 * - message queues
 * - anything else that requires access serialized access to shared resources
 *
 * Notably in Go `chan` is a first-class citizen, which uses some variant of this data structure under the hood.
 * Intended naive implementation will lose to Go's channels spectacularly in benchmarks
 * (about 3x slower in multi-thread communication). Since Go's consumers can run on the same machine thread as it's
 * producers - even advances solutions probably wouldn't beat Go, unless we migrate to green threads ourselves
 * (which is outside of scope for this excercise).
 *
 * NOTE: Don't forget to mpmc_queue_close (after all producers are done),
 * otherwise consumers would hang on mpmc_queue_pop.
 *
 */

#pragma once

#include <stdbool.h>
#include <stddef.h>
#include <stdlib.h>

#include "condvar.h"
#include "mutex.h"

typedef enum {
	MPMC_QUEUE_ERR_OK,
	MPMC_QUEUE_ERR_ALLOC,
	MPMC_QUEUE_ERR_IVARG,
	MPMC_QUEUE_ERR_RESOURCE,
	MPMC_QUEUE_ERR_EMPTY,
	MPMC_QUEUE_ERR_CLOSED,
	MPMC_QUEUE_ERR_UNKNOWN
} mpmc_queue_err_e;

/**
 * @brief Unbounded queue of fixed-size elements that any number of threads can push to and pop from.
 * @req
 * - `mpmc_queue_err_e err`: Status of the last mpmc_queue_pinit, including `MPMC_QUEUE_ERR_OK`.
 * - `mutex_t m`: Guards every other member.
 * - `condvar_t cv`: Wakes consumers sleeping in mpmc_queue_pop.
 */
typedef struct mpmc_queue_s mpmc_queue_t;

/**
 * @brief Initialize an empty, open queue in caller-provided storage.
 * @param[out] mpmcq Uninitialized or destroyed queue.
 * @param[in] elem_s Positive element size in bytes.
 * @param[in] n Positive initial capacity.
 * @post err is MPMC_QUEUE_ERR_IVARG for zero sizes or size overflow.
 * @post err is MPMC_QUEUE_ERR_ALLOC on allocation failure.
 * @post err is MPMC_QUEUE_ERR_RESOURCE if the OS is out of memory or lock objects.
 * @post On failure everything acquired so far is released and mpmcq is safe to destroy.
 */
static inline void mpmc_queue_pinit(mpmc_queue_t *const mpmcq, const size_t elem_s, const size_t n);

/**
 * @brief Allocate and initialize an empty, open queue.
 * @param[in] elem_s Positive element size in bytes.
 * @param[in] n Positive initial capacity.
 * @return Queue with status from mpmc_queue_pinit, or NULL if the queue object cannot be allocated.
 */
static inline mpmc_queue_t *mpmc_queue_init(const size_t elem_s, const size_t n);

/**
 * @brief Free queue storage and drop unread elements. Stored pointers remain caller-owned.
 * @param[in,out] mpmcq Queue, zero-initialized object or NULL.
 * @param[in] free_self Free the queue object if true or reset it if false.
 * @pre No thread uses mpmcq, so close it and join every producer and consumer first.
 */
static inline void mpmc_queue_destroy(mpmc_queue_t *const mpmcq, const bool free_self);

/**
 * @brief Append a copy of elem and wake one consumer.
 * @param[in,out] mpmcq Initialized queue.
 * @param[in] elem Source of elem_s bytes.
 * @return MPMC_QUEUE_ERR_OK once elem is stored.
 * @return MPMC_QUEUE_ERR_CLOSED if the queue is closed. Nothing is stored.
 * @return MPMC_QUEUE_ERR_ALLOC if growth fails. Nothing is stored and the queue stays usable.
 * @return MPMC_QUEUE_ERR_IVARG for a NULL argument.
 */
static inline mpmc_queue_err_e mpmc_queue_push(mpmc_queue_t *const mpmcq, const void *const elem);

/**
 * @brief Copy out the oldest element, sleeping while the queue is empty and open.
 * @param[in,out] mpmcq Initialized queue.
 * @param[out] container Destination for elem_s bytes.
 * @return MPMC_QUEUE_ERR_OK once an element is copied out.
 * @return MPMC_QUEUE_ERR_CLOSED if the queue is closed and empty. container is left untouched.
 * @return MPMC_QUEUE_ERR_IVARG for a NULL argument.
 */
static inline mpmc_queue_err_e mpmc_queue_pop(mpmc_queue_t *const mpmcq, void *const container);

/**
 * @brief Copy out the oldest element if there is one, without sleeping.
 * @param[in,out] mpmcq Initialized queue.
 * @param[out] container Destination for elem_s bytes.
 * @return MPMC_QUEUE_ERR_OK once an element is copied out.
 * @return MPMC_QUEUE_ERR_EMPTY if the queue is empty but open. container is left untouched.
 * @return MPMC_QUEUE_ERR_CLOSED if the queue is closed and empty. container is left untouched.
 * @return MPMC_QUEUE_ERR_IVARG for a NULL argument.
 */
static inline mpmc_queue_err_e mpmc_queue_try_pop(mpmc_queue_t *const mpmcq, void *const container);

/**
 * @brief Refuse further pushes and wake every consumer. Unread elements can still be popped.
 * @param[in,out] mpmcq Initialized queue.
 * @post Closing an already closed queue does nothing.
 */
static inline void mpmc_queue_close(mpmc_queue_t *const mpmcq);
