#!/bin/sh
set -eu

EXIT_USAGE=2

cd -- "$(dirname -- "$0")"

if [ "$#" -eq 0 ]; then
	set -- tests/test_*.c
elif [ "$#" -eq 1 ] && [ -f "tests/test_$1.c" ]; then
	set -- "tests/test_$1.c"
else
	echo "Usage: $0 [exercise] (e.g. $0 arena)" >&2
	exit "$EXIT_USAGE"
fi

for source in "$@"; do
	test=${source##*/}
	test=${test%.c}
	make "$test"
	valgrind --tool=memcheck \
		--leak-check=full \
		--show-leak-kinds=all \
		--errors-for-leak-kinds=all \
		--track-origins=yes \
		--error-exitcode=1 \
		"./build/$test"

	# Using helgrind to catch data races
	case "$test" in
	test_mutex | test_condvar | test_waitgroup | test_mpmcqueue | test_threadpool)
		valgrind --tool=helgrind \
			--error-exitcode=1 \
			"./build/$test"
		;;
	esac
done
