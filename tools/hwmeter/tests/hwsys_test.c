#include <errno.h>
#include <signal.h>
#include <stddef.h>
#include <stdint.h>
#include <string.h>
#include <sys/stat.h>
#include <unistd.h>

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

typedef struct hwsys_dir_seen {
    uint32_t count;
    bool saw_dot;
    bool saw_long;
    bool saw_short;
} hwsys_dir_seen;

enum { HWSYS_DEEP_STEPS = 7, HWSYS_DEEP_MAX = 1408, HWSYS_PARENT_LEN = 1037, HWSYS_LONG_CHILD = 250, HWSYS_SHORT_CHILD = 10 };

static char test_deep_buf[HWSYS_DEEP_MAX];
static size_t test_deep_len[HWSYS_DEEP_STEPS];

static bool hwsys_test_take_dir(void *ctx, const char *name) {
    hwsys_dir_seen *seen = ctx;
    if (strcmp(name, ".") == 0 || strcmp(name, "..") == 0) {
        seen->saw_dot = true;
    }
    seen->count++;
    return true;
}

static bool hwsys_test_take_deep(void *ctx, const char *name) {
    hwsys_dir_seen *seen = ctx;
    size_t length = strlen(name);
    if (length == HWSYS_LONG_CHILD && name[0] == 'c') {
        seen->saw_long = true;
    }
    if (length == HWSYS_SHORT_CHILD && name[0] == 'd') {
        seen->saw_short = true;
    }
    seen->count++;
    return true;
}

static bool hwsys_test_push_dir(size_t *length, char fill, size_t count) {
    size_t base = *length;
    if (base + 1u + count >= sizeof test_deep_buf) {
        return false;
    }
    test_deep_buf[base] = '/';
    memset(test_deep_buf + base + 1u, fill, count);
    *length = base + 1u + count;
    test_deep_buf[*length] = '\0';
    return mkdir(test_deep_buf, 0700u) == 0;
}

static void hwsys_test_drop_deep(size_t made_steps, bool made_long, bool made_short) {
    if (made_short) {
        test_deep_buf[HWSYS_PARENT_LEN] = '/';
        memset(test_deep_buf + HWSYS_PARENT_LEN + 1u, 'd', HWSYS_SHORT_CHILD);
        test_deep_buf[HWSYS_PARENT_LEN + 1u + HWSYS_SHORT_CHILD] = '\0';
        (void)rmdir(test_deep_buf);
    }
    if (made_long) {
        test_deep_buf[HWSYS_PARENT_LEN] = '/';
        memset(test_deep_buf + HWSYS_PARENT_LEN + 1u, 'c', HWSYS_LONG_CHILD);
        test_deep_buf[HWSYS_PARENT_LEN + 1u + HWSYS_LONG_CHILD] = '\0';
        (void)rmdir(test_deep_buf);
    }
    while (made_steps > 0u) {
        made_steps--;
        test_deep_buf[test_deep_len[made_steps]] = '\0';
        (void)rmdir(test_deep_buf);
    }
}

static void hwsys_test_list_dirs(ctest_t *test) {
    hwsys_dir_seen seen = {0, false, false, false};
    CHECK_EQ_I64(test, hwsys_list_dirs(NULL, "no-such-folder", hwsys_test_take_dir, &seen), -ENOENT);
    CHECK_EQ_I64(test, hwsys_list_dirs(NULL, ".", hwsys_test_take_dir, &seen), 0);
    CHECK(test, !seen.saw_dot);
}

static bool hwsys_test_build_deep(size_t *made_steps, bool *made_long, bool *made_short) {
    size_t length = 10u;
    size_t long_len;
    size_t short_len;
    memcpy(test_deep_buf, "hwdir_deep", length);
    test_deep_buf[length] = '\0';
    if (mkdir(test_deep_buf, 0700u) != 0) {
        return false;
    }
    test_deep_len[(*made_steps)++] = length;
    for (size_t pos = 0; pos < 5u; pos++) {
        if (!hwsys_test_push_dir(&length, 'a', 200u)) {
            return false;
        }
        test_deep_len[(*made_steps)++] = length;
    }
    if (!hwsys_test_push_dir(&length, 'b', 21u) || length != HWSYS_PARENT_LEN) {
        return false;
    }
    test_deep_len[(*made_steps)++] = length;
    long_len = length;
    short_len = length;
    *made_long = hwsys_test_push_dir(&long_len, 'c', HWSYS_LONG_CHILD);
    *made_short = hwsys_test_push_dir(&short_len, 'd', HWSYS_SHORT_CHILD);
    test_deep_buf[HWSYS_PARENT_LEN] = '\0';
    return *made_long && *made_short;
}

static void hwsys_test_list_dirs_deep(ctest_t *test) {
    hwsys_dir_seen seen = {0, false, false, false};
    size_t made_steps = 0;
    bool made_long = false;
    bool made_short = false;
    int64_t result = -1;
    if (hwsys_test_build_deep(&made_steps, &made_long, &made_short)) {
        result = hwsys_list_dirs(NULL, test_deep_buf, hwsys_test_take_deep, &seen);
    }
    hwsys_test_drop_deep(made_steps, made_long, made_short);
    CHECK_EQ_I64(test, result, 0);
    CHECK_EQ_U64(test, seen.count, 2u);
    CHECK(test, seen.saw_long);
    CHECK(test, seen.saw_short);
}

CTEST_SUITE(
    "hwsys",
    {"read", hwsys_test_read},
    {"errors", hwsys_test_errors},
    {"wait", hwsys_test_wait},
    {"folder", hwsys_test_folder},
    {"space", hwsys_test_space},
    {"stop", hwsys_test_stop},
    {"list_dirs", hwsys_test_list_dirs},
    {"list_dirs_deep", hwsys_test_list_dirs_deep})
