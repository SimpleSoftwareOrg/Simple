#include <errno.h>
#include <signal.h>
#include <stddef.h>
#include <stdint.h>
#include <string.h>

#include "ctest/ctest.h"
#include "lib/io/posix_clock/posix_clock.h"
#include "lib/io/posix_fs/posix_fs.h"
#include "tools/hwmeter/hwsys.h"

static char test_text[4096];
static posix_clock_t test_clock;
static posix_fs_t test_files;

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

static void hwsys_test_folder(ctest_t *test) {
    ports_kfs_t folder;
    uint64_t left = 0;
    CHECK(test, !hwsys_open_folder(&test_files, "no-such-folder", &folder));
    CHECK_EQ_I64(test, hwsys_reading.read_text(NULL, "no-such-folder", test_text, sizeof test_text), -ENOENT);
    CHECK(test, !hwsys_open_folder(&test_files, "/proc/self/stat", &folder));
    CHECK(test, hwsys_open_folder(&test_files, ".", &folder));
    CHECK_EQ_I64(test, folder.ops->free_bytes(folder.ctx, &left), PORTS_KFS_OK);
    posix_fs_close(&test_files);
}

static void hwsys_test_space(ctest_t *test) {
    hwspace space;
    CHECK(test, hwsys_reading.space(NULL, ".", &space));
    CHECK(test, space.size_kib > 0 && space.free_kib >= 0 && space.free_kib <= space.size_kib);
    CHECK(test, !hwsys_reading.space(NULL, "no-such-folder", &space));
}

static void hwsys_test_stop(ctest_t *test) {
    hwloop_now before;
    hwloop_now after;
    CHECK(test, posix_clock_init_real(&test_clock));
    CHECK(test, hwsys_catch_stop() && !hwsys_running.stopping(NULL));
    for (int32_t again = 0; again < 3; again++) {
        CHECK_EQ_I64(test, raise(SIGTERM), 0);
        CHECK_EQ_I64(test, raise(SIGINT), 0);
        CHECK(test, hwsys_running.stopping(NULL));
    }
    CHECK(test, hwsys_running.now(&test_clock, &before));
    CHECK(test, hwsys_running.wait_until(&test_clock, before.steady_ms + 20000));
    CHECK(test, hwsys_running.now(&test_clock, &after));
    CHECK(test, after.steady_ms < before.steady_ms + 10000);
}

CTEST_SUITE(
    "hwsys",
    {"read", hwsys_test_read},
    {"errors", hwsys_test_errors},
    {"wait", hwsys_test_wait},
    {"folder", hwsys_test_folder},
    {"space", hwsys_test_space},
    {"stop", hwsys_test_stop})
