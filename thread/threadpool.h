/**
 * @file threadpool.h
 * @author you
 * @brief Thread pool exercise.
 * @req mpmcqueue.h thread.h
 *
 * (@usatiynyan) I personally see usage of thread pools (as well as green threads) 
 *               as basic mechanical sympathy towards the machines our code runs on.
 *
 * Thread pool allows us to efficiently reuse resources dedicated by an OS.
 * Setup of a single thread usually consists of:
 * - allocation of a stack for the thread
 * - initialization of thread-local storage
 * Which we can avoid paying for by reusing already created threads.
 *
 * How to choose amount of thread pool's workers:
 * - Equal to amount of cpu threads for cpu-heavy workloads
 * - More for IO heavy workloads (measure yourself)
 *
 * Hard (additional excercise, after initial implementation):
 * Try reimplementing mpmcqueue with intrusive linked list under the hood:
 * - it requires implementing new header in dsa, or for simplicity - just add `next` pointer to `task_s`; still `push`
 * and `pop` procedures would be required
 * - the goal is to avoid allocating a separate queue storage, since task_t-s would represent the queue themselves
 *   (task_t-s themselves could live on a stack, or allocated somewhere on dedicated thread-local arena)
 *
 */

#pragma once

#include <stdbool.h>
#include <stddef.h>
#include <stdlib.h>

#include "mpmcqueue.h"
#include "thread.h"

typedef enum {
	THREAD_POOL_ERR_OK,
	THREAD_POOL_ERR_ALLOC,
	THREAD_POOL_ERR_IVARG,
	THREAD_POOL_ERR_RESOURCE,
	THREAD_POOL_ERR_CLOSED,
	THREAD_POOL_ERR_UNKNOWN
} thread_pool_err_e;

/**
 * @brief Unit of work the caller embeds in their own struct, so submitting never allocates.
 * @req
 * - `task_callback_t cb`: Function the worker calls with this task.
 *
 * HINT: This is a "base" for your task (see ["OOP in C lol"](https://www.youtube.com/watch?v=exFElu1cpH8) ).
 */
typedef struct task_s task_t;

/**
 * @brief Function pointer that:
 * - takes task_t* as an argument
 */
typedef void* task_callback_t;

/**
 * @brief Fixed set of worker threads that pick up submitted tasks in submission order.
 * @req
 * - `thread_pool_err_e err`: Status of the last thread_pool_pinit, including `THREAD_POOL_ERR_OK`.
 * - `thread_t *workers`: Array of workers_count worker threads.
 * - `size_t workers_count`: Number of worker threads.
 */
typedef struct thread_pool_s thread_pool_t;

/**
 * @brief Close the queue, let the workers finish every queued task and join them.
 * @param[in,out] tp Initialized pool, possibly stopped already.
 * @pre Not called from inside a task, since a worker cannot join itself.
 * @post Every task submitted before the stop has run, and later submissions fail with THREAD_POOL_ERR_CLOSED.
 * @post Stopping a stopped pool does nothing.
 */
static inline void thread_pool_stop(thread_pool_t *const tp);

/**
 * @brief Start workers_count workers in caller-provided storage.
 * @param[out] tp Uninitialized or destroyed pool. It must not move until destroyed, the workers point to it.
 * @param[in] workers_count Positive number of worker threads, e.g. thread_cpu_count().
 * @post err is THREAD_POOL_ERR_IVARG for zero workers.
 * @post err is THREAD_POOL_ERR_ALLOC on allocation failure.
 * @post err is THREAD_POOL_ERR_RESOURCE if the OS refuses to create a thread or lock.
 * @post On failure the started workers are joined, everything is released and tp is safe to destroy.
 */
static inline void thread_pool_pinit(thread_pool_t *const tp, const size_t workers_count);

/**
 * @brief Allocate a pool object and start workers_count workers in it.
 * @param[in] workers_count Positive number of worker threads, e.g. thread_cpu_count().
 * @return Pool with status from thread_pool_pinit, or NULL if the pool object cannot be allocated.
 */
static inline thread_pool_t *thread_pool_init(const size_t workers_count);

/**
 * @brief Stop the pool if it is still running, then release it. Tasks remain caller-owned.
 * @param[in,out] tp Pool, zero-initialized object or NULL.
 * @param[in] free_self Free the pool object if true or reset it if false.
 * @pre Not called from inside a task.
 */
static inline void thread_pool_destroy(thread_pool_t *const tp, const bool free_self);

/**
 * @brief Queue a task for the next free worker. Tasks may submit more tasks.
 * @param[in,out] tp Initialized pool.
 * @param[in,out] task Task with a callback. It must stay valid until its callback returns.
 * @pre Task must stay valid for it's duration.
 * @return THREAD_POOL_ERR_OK once the task is queued.
 * @return THREAD_POOL_ERR_CLOSED if the pool is stopping or stopped. The task never runs.
 * @return THREAD_POOL_ERR_ALLOC if the queue cannot grow. The task never runs.
 * @return THREAD_POOL_ERR_IVARG for a NULL pool, task or callback.
 */
static inline thread_pool_err_e thread_pool_submit(thread_pool_t *const tp, task_t *const task);
