/**
 * @file mutex.h
 * @author you
 * @brief Mutex exercise.
 * @req platform.h
 *
 * You can go two ways in this excercise, for initial impl easy path is recommended:
 * More detailed hints for custom implementation are out of scope for this repo.
 *
 * Easy:
 * - lookup pthread manual and find similarly sounding procedures
 *
 * Medium:
 * - implement your own mutex using either:
 *   - single atomic to create a spin-lock
 *     (you might want to add something like platform-specific sleep to reduce contention in busy wait)
 *   - two atomics (one for waiters, one for mutex state)
 *   - single 3-state atomic (most optimal solution)
 * - lookup Futex on LINUX or WaitOnAddress/WakeByAddressSingle/WakeByAddressAll on WINDOWS,
 *   and see how you could implement wait/notify_one/notify_all
 *
 * NOTE: You might notice, that signatures below omit mutex_try_lock - this is done intentionally.
 * try_lock is usually misused to implement busy waiting, which is often an antipattern in multithreaded programming.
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
#elif PLATFORM_WINDOWS
#include <windows.h>
#endif

typedef enum {
	MUTEX_ERR_OK,
	MUTEX_ERR_RESOURCE,
	MUTEX_ERR_UNKNOWN
} mutex_err_e;

/**
 * @brief Lock that at most one thread holds at a time.
 * @req
 * - `mutex_err_e err`: Status of the last mutex_pinit, including `MUTEX_ERR_OK`.
 */
typedef struct mutex_s mutex_t;

/**
 * @brief Initialize an unlocked mutex in caller-provided storage.
 * @param[out] m Uninitialized or destroyed mutex.
 * @post err is MUTEX_ERR_RESOURCE if the OS is out of memory or lock objects.
 * @post On failure m is safe to destroy.
 */
static inline void mutex_pinit(mutex_t *const m);

/**
 * @brief Allocate and initialize an unlocked mutex.
 * @return Mutex with status from mutex_pinit, or NULL if the object cannot be allocated.
 */
static inline mutex_t *mutex_init(void);

/**
 * @brief Release the native lock.
 * @param[in,out] m Unlocked mutex, zero-initialized object or NULL.
 * @param[in] free_self Free the mutex object if true or reset it if false.
 * @pre No thread holds or waits for m.
 */
static inline void mutex_destroy(mutex_t *const m, const bool free_self);

/**
 * @brief Block until the calling thread holds m.
 * @param[in,out] m Initialized mutex.
 * @pre The calling thread does not already hold m.
 * @post Leaves err untouched, since other threads may lock m at the same time.
 */
static inline void mutex_lock(mutex_t *const m);

/**
 * @brief Release m so another thread can take it.
 * @param[in,out] m Mutex held by the calling thread.
 * @post Leaves err untouched, since other threads may lock m at the same time.
 */
static inline void mutex_unlock(mutex_t *const m);
