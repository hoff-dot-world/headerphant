/**
 * @file thread.h
 * @author you
 * @brief Thread exercise.
 * @req platform.h
 *
 * This is an entrypoint to do any crossplatform work with threads.
 * You will find this excercise pretty easy to do on POSIX systems, so no more hints.
 *
 */

#pragma once

#include <stdbool.h>
#include <stddef.h>
#include <stdlib.h>

#include "platform.h"

#if PLATFORM_POSIX
#include <errno.h>
#include <pthread.h>
#include <sched.h>
#include <unistd.h>
#elif PLATFORM_WINDOWS
#include <windows.h>
#include <process.h>
#endif

typedef enum {
	THREAD_ERR_OK,
	THREAD_ERR_IVARG,
	THREAD_ERR_RESOURCE,
	THREAD_ERR_UNKNOWN
} thread_err_e;

/**
 * @brief Function pointer that:
 * - takes user_data as an argument
 * - returns void* on POSIX or uint32_t on WINDOWS
 */
typedef void* thread_callback_t;

/**
 * @brief Handle to one OS thread.
 * @req
 * - `thread_err_e err`: Status of the last call, including `THREAD_ERR_OK`.
 * - `handle`: Native handle, `pthread_t` on POSIX and `HANDLE` on Windows.
 *
 */
typedef struct thread_s thread_t;

/**
 * @brief Start a thread in caller-provided storage.
 * @param[out] t Uninitialized or destroyed thread.
 * @param[in] cb Function the new thread runs.
 * @param[in] user_data Argument passed to cb.
 * @post err is THREAD_ERR_IVARG for a NULL callback.
 * @post err is THREAD_ERR_RESOURCE if the OS refuses to create the thread.
 * @post On failure no thread runs and t is safe to destroy.
 */
static inline void thread_pinit(thread_t *const t, const thread_callback_t cb, void *const user_data);

/**
 * @brief Allocate a thread object and start a thread in it.
 * @param[in] cb Function the new thread runs.
 * @param[in] user_data Argument passed to cb.
 * @return Thread with status from thread_pinit, or NULL if the object cannot be allocated.
 */
static inline thread_t *thread_init(const thread_callback_t cb, void *const user_data);

/**
 * @brief Wait for the thread to finish and release it.
 * @param[in,out] t Started thread.
 * @param[out] ret Receives the callback's return value, or NULL to discard it.
 * @post err is THREAD_ERR_IVARG if t was never started, already joined or detached.
 * @post err is THREAD_ERR_RESOURCE if a thread tries to join itself.
 */
static inline void thread_join(thread_t *const t, void **const ret);

/**
 * @brief Let the thread run on its own. Its resources are released when it finishes.
 * @param[in,out] t Started thread.
 * @post err is THREAD_ERR_IVARG if t was never started, already joined or detached.
 * @post The callback's return value is discarded.
 */
static inline void thread_detach(thread_t *const t);

/**
 * @brief Join the thread if it is still joinable, then release the object.
 * @param[in,out] t Thread, zero-initialized object or NULL.
 * @param[in] free_self Free the thread object if true or reset it if false.
 */
static inline void thread_destroy(thread_t *const t, const bool free_self);

/**
 * @brief Give OS opportunity to schedule other work on current cpu thread (useful for backoff).
 */
static inline void thread_yield(void);

/**
 * @brief Number of CPUs currently available to run threads.
 * @return At least 1, even if the OS cannot tell.
 */
static inline size_t thread_cpu_count(void);
