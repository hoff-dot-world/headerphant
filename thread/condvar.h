/**
 * @file condvar.h
 * @author you
 * @brief Condition variable exercise.
 * @req mutex.h platform.h
 *
 * Requires mutex for lock/unlock procedures during wait.
 * Building up on mutex impl you have the same 2 ways, easy is the recommended one.
 *
 * Easy:
 * - lookup pthread manual and find similarly sounding procedures
 *
 * Medium:
 * - implement your own using:
 *   - a single mutex for condvar state
 *   - lookup Futex on LINUX or WaitOnAddress/WakeByAddressSingle/WakeByAddressAll on WINDOWS,
 *
 * NOTE: After condvar_wait returns you are obligated to check the synchronized variable, because "spurious wakeups" can
 * happen, and condvar itself does not guarantee that it woke up from notify (and not by an OS).
 * So usually an outside `while` loop is required for correctness.
 *
 */

#pragma once

#include <stdbool.h>
#include <stddef.h>
#include <stdlib.h>

#include "mutex.h"
#include "platform.h"

#if PLATFORM_POSIX
#include <errno.h>
#include <pthread.h>
#elif PLATFORM_WINDOWS
#include <windows.h>
#endif

typedef enum {
	CONDVAR_ERR_OK,
	CONDVAR_ERR_RESOURCE,
	CONDVAR_ERR_UNKNOWN
} condvar_err_e;

/**
 * @brief Place where threads sleep until another thread tells them something changed.
 * @req
 * - `condvar_err_e err`: Status of the last condvar_pinit, including `CONDVAR_ERR_OK`.
 */
typedef struct condvar_s condvar_t;

/**
 * @brief Initialize a condition variable with no waiters in caller-provided storage.
 * @param[out] cv Uninitialized or destroyed condition variable.
 * @post err is CONDVAR_ERR_RESOURCE if the OS is out of memory or condition variables.
 * @post On failure cv is safe to destroy.
 */
static inline void condvar_pinit(condvar_t *const cv);

/**
 * @brief Allocate and initialize a condition variable with no waiters.
 * @return Condition variable with status from condvar_pinit, or NULL if the object cannot be allocated.
 */
static inline condvar_t *condvar_init(void);

/**
 * @brief Release the native condition variable.
 * @param[in,out] cv Condition variable, zero-initialized object or NULL.
 * @param[in] free_self Free the condition variable object if true or reset it if false.
 * @pre No thread waits on cv.
 */
static inline void condvar_destroy(condvar_t *const cv, const bool free_self);

/**
 * @brief Release m, sleep until notified and take m again before returning.
 * @param[in,out] cv Initialized condition variable.
 * @param[in,out] m Mutex held by the calling thread.
 * @pre Every thread waiting on cv at the same time passes the same m.
 * @post The calling thread holds m. Check your condition again, it may still be false.
 * @post Leaves err untouched, since other threads may use cv at the same time.
 */
static inline void condvar_wait(condvar_t *const cv, mutex_t *const m);

/**
 * @brief Wake at least one thread waiting on cv, if there is any.
 * @param[in,out] cv Initialized condition variable.
 * @post Leaves err untouched, since other threads may use cv at the same time.
 */
static inline void condvar_notify_one(condvar_t *const cv);

/**
 * @brief Wake every thread waiting on cv.
 * @param[in,out] cv Initialized condition variable.
 * @post Leaves err untouched, since other threads may use cv at the same time.
 */
static inline void condvar_notify_all(condvar_t *const cv);
