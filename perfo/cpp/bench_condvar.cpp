#include <condition_variable>
#include <memory>
#include <mutex>
#include <string_view>
#include <thread>

#include "bench.h"

struct table_t {
	std::mutex m;
	std::condition_variable cv;
	size_t turn = 0U;
	size_t count = 0U;
};

static void bench_reply(table_t &t) {
	std::unique_lock<std::mutex> lock(t.m);
	for (size_t i = 0U; i < t.count; i++) {
		t.cv.wait(lock, [&t] { return t.turn % 2U == 1U; });
		t.turn++;
		t.cv.notify_one();
	}
}

static bool bench_ping_pong(table_t &t, uint64_t *const elapsed, uint64_t *const checksum) {
	std::thread other(bench_reply, std::ref(t));

	const uint64_t start = bench_start();

	{
		std::unique_lock<std::mutex> lock(t.m);
		for (size_t i = 0U; i < t.count; i++) {
			t.turn++;
			t.cv.notify_one();

			t.cv.wait(lock, [&t] { return t.turn % 2U == 0U; });
		}
	}

	*elapsed += bench_elapsed(start);

	other.join();

	*checksum += t.turn / 2U;
	return true;
}

bool bench_run(const char *const name, const size_t count, const size_t capacity,
	uint64_t *const elapsed, uint64_t *const checksum) {
	const std::string_view op(name);

	if (op != "ping_pong" || capacity != 1U) {
		return false;
	}

	// # HAND A TURN TO ANOTHER THREAD AND WAIT FOR IT TO COME BACK #

	const auto t = std::make_unique<table_t>();
	t->count = count;
	return bench_ping_pong(*t, elapsed, checksum);
}
