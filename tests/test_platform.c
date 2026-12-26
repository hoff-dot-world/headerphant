#undef NDEBUG // Keep test assertions enabled in every build.
#include <assert.h>
#include <stdio.h>

#include "platform.h"

// # EVERY MACRO MUST EXIST AND EXPAND TO AN INTEGER CONSTANT #

#if !defined(PLATFORM_LINUX) || !defined(PLATFORM_APPLE) || !defined(PLATFORM_WINDOWS) || \
	!defined(PLATFORM_POSIX)
#error "platform.h must define PLATFORM_LINUX, PLATFORM_APPLE, PLATFORM_WINDOWS and PLATFORM_POSIX"
#endif

#if PLATFORM_LINUX + PLATFORM_APPLE + PLATFORM_WINDOWS != 1
#error "exactly one of PLATFORM_LINUX, PLATFORM_APPLE and PLATFORM_WINDOWS must be 1"
#endif

#if PLATFORM_POSIX != (PLATFORM_LINUX || PLATFORM_APPLE)
#error "PLATFORM_POSIX must be 1 exactly on Linux and Apple targets"
#endif

static void values(void) {
	printf("[HEADERPHANT] (platform): Checking macros are 0 or 1 in ordinary expressions...");

	_Static_assert(PLATFORM_LINUX == 0 || PLATFORM_LINUX == 1, "PLATFORM_LINUX must be 0 or 1");
	_Static_assert(PLATFORM_APPLE == 0 || PLATFORM_APPLE == 1, "PLATFORM_APPLE must be 0 or 1");
	_Static_assert(PLATFORM_WINDOWS == 0 || PLATFORM_WINDOWS == 1, "PLATFORM_WINDOWS must be 0 or 1");
	_Static_assert(PLATFORM_POSIX == 0 || PLATFORM_POSIX == 1, "PLATFORM_POSIX must be 0 or 1");

	// Macros defined with a trailing semicolon or stray tokens break here.
	const int platforms[] = {PLATFORM_LINUX, PLATFORM_APPLE, PLATFORM_WINDOWS};
	int total = 0;
	for (size_t i = 0U; i < sizeof(platforms) / sizeof(platforms[0]); i++) {
		total += platforms[i];
	}
	assert(total == 1);

	printf("PASS\n");
}

static void detected(void) {
	printf("[HEADERPHANT] (platform): Detected target is ");

#if PLATFORM_LINUX
	printf("Linux");
#elif PLATFORM_APPLE
	printf("Apple");
#elif PLATFORM_WINDOWS
	printf("Windows");
#endif

	printf(PLATFORM_POSIX ? " (POSIX)...PASS\n" : "...PASS\n");
}

int main(void) {
	values();
	detected();
	return 0;
}
