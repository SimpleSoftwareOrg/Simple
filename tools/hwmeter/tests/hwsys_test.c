#include <errno.h>
#include <stddef.h>
#include <stdint.h>
#include <string.h>

#include "ctest/ctest.h"
#include "lib/io/posix_clock/posix_clock.h"
#include "tools/hwmeter/hwsys.h"

static char test_text[4096];
static posix_clock_t test_clock;

static void hwsys_test_read(ctest_t *test) {
    int64_t length = hwsys_reading.read_text(NULL, "/proc/self/cgroup", test_text, sizeof test_text);
    CHECK(test, length > 0 && length < (int64_t)sizeof test_text);
    CHECK_EQ_I64(test, test_text[length - 1], '\n');
    CHECK_EQ_I64(test, hwsys_reading.read_text(NULL, "/proc/self/cgroup", test_text, 3), 3);
}

static void hwsys_test_errors(ctest_t *test) {
    CHECK_EQ_I64(test, hwsys_reading.read_text(NULL, "/proc/self/no-such-file", test_text, sizeof test_text), -ENOENT);
    CHECK_EQ_I64(test, hwsys_reading.read_text(NULL, "/proc", test_text, sizeof test_text), -EISDIR);
}

static void hwsys_test_wait(ctest_t *test) {
    hwloop_now before;
    hwloop_now after;
    CHECK(test, posix_clock_init_real(&test_clock));
    CHECK(test, hwsys_running.now(&test_clock, &before));
    CHECK(test, hwsys_running.wait_until(&test_clock, before.steady_ms + 30));
    CHECK(test, hwsys_running.now(&test_clock, &after));
    CHECK(test, after.steady_ms >= before.steady_ms + 30);
    CHECK(test, before.utc_ms > 0 && after.self_us >= before.self_us);
    CHECK(test, after.self_us - before.self_us < 25000);
    CHECK(test, hwsys_running.wait_until(&test_clock, before.steady_ms));
}

CTEST_SUITE("hwsys", {"read", hwsys_test_read}, {"errors", hwsys_test_errors}, {"wait", hwsys_test_wait})
