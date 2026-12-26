/**
 * @file waitgroup.h
 * @author you
 * @brief Wait group exercise.
 * @req mutex.h condvar.h platform.h
 *
 * Often we want to wait for a batch of parallel work to complete. The parallel-aware languages like Go already
 * implement WaitGroup in their standard library, so in benchmarks, if we go the easy route, our solution might be 2-3x
 * worse than the reference one. Fear not as these are only 20-30ns of work in practice.
 *
 * Like in other excercises there are several ways of completing this task, easy is recommended:
 * Easy:
 * - use mutex and condvar to synchronise the counter and signal to waiters
 *
 * Medium:
 * - use a single atomic and futex (or wake/wait on address) to implement a lightweight signalling counter
 * - adding and completing work becomes lock-free
 * - keep your counter bit-size as the platform dictates
 * - helgrind tests (which test.sh waitgroup runs) will fail without annotations in Hard (helgrind understands only pthread primitives)
 *
 * Hard (Medium, then teach helgrind about it):
 * - include <valgrind/helgrind.h> and mark the handoff yourself:
 *   - ANNOTATE_HAPPENS_BEFORE(&counter) in wait_group_done, before the decrement
 *   - ANNOTATE_HAPPENS_AFTER(&counter) in wait_group_wait, once it has seen the counter at zero
 * - helgrind tests should pass after that
 *
 * NOTE: When using, always do wait_group_add BEFORE work starts (schedule on another thread or executed immediately),
 * so the happens-before relationship is preserved:
 * - work added
 * - work completed
 * otherwise work can race in parallel and mess up our counters like so:
 * - (on another thread) work completed
 * - work added
 *
 */

#pragma once

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>
#include <stdlib.h>

#include "condvar.h"
#include "mutex.h"

typedef enum {
	WAIT_GROUP_ERR_OK,
	WAIT_GROUP_ERR_IVARG,
	WAIT_GROUP_ERR_RESOURCE,
	WAIT_GROUP_ERR_UNKNOWN
} wait_group_err_e;

/**
 * @brief Counter of unfinished work that threads can sleep on until it drops to zero.
 * @req
 * - `wait_group_err_e err`: Status of the last wait_group_pinit, including `WAIT_GROUP_ERR_OK`.
 *
 */
typedef struct wait_group_s wait_group_t;

/**
 * @brief Initialize a wait group with a count of zero in caller-provided storage.
 * @param[out] wg Uninitialized or destroyed wait group.
 * @post err is WAIT_GROUP_ERR_RESOURCE if the OS is out of memory or lock objects.
 * @post On failure everything acquired so far is released and wg is safe to destroy.
 */
static inline void wait_group_pinit(wait_group_t *const wg);

/**
 * @brief Allocate and initialize a wait group with a count of zero.
 * @return Wait group with status from wait_group_pinit, or NULL if the object cannot be allocated.
 */
static inline wait_group_t *wait_group_init(void);

/**
 * @brief Release the native lock and condition variable.
 * @param[in,out] wg Wait group, zero-initialized object or NULL.
 * @param[in] free_self Free the wait group object if true or reset it if false.
 * @pre No thread waits on or uses wg.
 */
static inline void wait_group_destroy(wait_group_t *const wg, const bool free_self);

/**
 * @brief Expect n more units of work.
 * @param[in,out] wg Initialized wait group.
 * @param[in] n Units to add.
 * @return WAIT_GROUP_ERR_OK once count has grown by n.
 * @return WAIT_GROUP_ERR_IVARG for a NULL wait group or if count would overflow. count is left untouched.
 */
static inline wait_group_err_e wait_group_add(wait_group_t *const wg, const size_t n);

/**
 * @brief Mark one unit of work as finished, waking every waiter if it was the last one.
 * @param[in,out] wg Initialized wait group.
 * @return WAIT_GROUP_ERR_OK once count has dropped by one.
 * @return WAIT_GROUP_ERR_IVARG for a NULL wait group or if count is already zero. count stays zero.
 */
static inline wait_group_err_e wait_group_done(wait_group_t *const wg);

/**
 * @brief Sleep until count is zero. Returns straight away if it already is.
 * @param[in,out] wg Initialized wait group.
 * @post Everything the other threads did before their last wait_group_done is visible to the caller.
 */
static inline void wait_group_wait(wait_group_t *const wg);
