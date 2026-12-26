/**
 * @file platform.h
 * @author you
 * @brief Platform detection exercise.
 *
 * This excercise required only if you plan to implement excercises from thread/.
 * Otherwise it's often useful to account for platform specific headers and procedures, especially in single header libraries.
 * Code there would not be tested fully unless you build it on different OS-es.
 *
 */

#pragma once

/**
 * @brief Target operating system, as integer constants usable in `#if`.
 * @req
 * - `PLATFORM_LINUX`: 1 when targeting Linux, otherwise 0.
 * - `PLATFORM_APPLE`: 1 when targeting an Apple OS (macOS, iOS, ...), otherwise 0.
 * - `PLATFORM_WINDOWS`: 1 when targeting Windows, 32- or 64-bit, otherwise 0.
 * - `PLATFORM_POSIX`: 1 when the target provides POSIX threads (Linux or Apple), otherwise 0.
 * @post Exactly one of LINUX, APPLE and WINDOWS is 1.
 * @post Any other target stops compilation with `#error`.
 */

#define PLATFORM_LINUX 1
#define PLATFORM_APPLE 0
#define PLATFORM_WINDOWS 0
#define PLATFORM_POSIX 1
