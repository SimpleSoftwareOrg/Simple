#include <stdbool.h>
#include <stdint.h>
#include <string.h>
#include <sys/stat.h>

#include "ctest/ctest.h"
#include "lib/base/core/str.h"
#include "lib/sim/stepdisk/stepdisk.h"

static stepdisk g_disk;
static uint64_t g_seen;
static uint32_t g_calls;

static core_str_t book(void) {
    return core_str_from_cstr("book");
}

static uint64_t size_now(void) {
    ports_kfs_t port = stepdisk_port(&g_disk);
    size_t bytes = 0;
    ports_kfs_err_t result = port.ops->read_all(port.ctx, book(), (ports_room_t){NULL, 0}, &bytes);
    return result == PORTS_KFS_OK || result == PORTS_KFS_E_TOO_BIG ? bytes : UINT64_MAX;
}

static ports_kfs_err_t append(const char *text) {
    ports_kfs_t port = stepdisk_port(&g_disk);
    return port.ops->append_sync(port.ctx, book(), text, strlen(text));
}

static ports_kfs_err_t read_book(size_t *bytes) {
    ports_kfs_t port = stepdisk_port(&g_disk);
    char into[16] = {0};
    return port.ops->read_at(port.ctx, book(), (ports_kfs_window_t){0, into, sizeof into}, bytes);
}

static void cut_to_two(void) {
    ports_kfs_t port = stepdisk_port(&g_disk);
    g_calls++;
    (void)port.ops->truncate(port.ctx, book(), 2);
}

static void look(void) {
    g_calls++;
    g_seen = size_now();
}

static const stepdisk_ops cut_to_two_ops = {.call = cut_to_two};
static const stepdisk_ops look_ops = {.call = look};

static void t_a_call_comes_before_or_after_the_size(ctest_t *test) {
    size_t bytes = 0;
    CHECK(test, stepdisk_open(&g_disk));
    CHECK_EQ_I64(test, append("123456"), PORTS_KFS_OK);
    g_calls = 0;
    stepdisk_at_step(&g_disk, 1, &cut_to_two_ops);
    CHECK(test, stepdisk_waits(&g_disk));
    CHECK_EQ_I64(test, read_book(&bytes), PORTS_KFS_OK);
    CHECK_EQ_U64(test, bytes, 2);
    CHECK(test, !stepdisk_waits(&g_disk));
    CHECK_EQ_I64(test, append("3456"), PORTS_KFS_OK);
    stepdisk_at_step(&g_disk, 2, &cut_to_two_ops);
    CHECK_EQ_I64(test, read_book(&bytes), PORTS_KFS_E_IO);
    CHECK_EQ_U64(test, size_now(), 2);
    CHECK_EQ_U64(test, g_calls, 2);
    CHECK(test, stepdisk_close(&g_disk));
}

static void t_a_failed_sync_shows_the_bytes_first(ctest_t *test) {
    CHECK(test, stepdisk_open(&g_disk));
    CHECK_EQ_I64(test, append("12"), PORTS_KFS_OK);
    g_calls = 0;
    stepdisk_fail_sync(&g_disk, 2, &look_ops);
    CHECK_EQ_I64(test, append("34"), PORTS_KFS_OK);
    CHECK_EQ_I64(test, append("56"), PORTS_KFS_E_IO);
    CHECK_EQ_U64(test, g_seen, 6);
    CHECK_EQ_U64(test, size_now(), 4);
    CHECK_EQ_I64(test, append("56"), PORTS_KFS_OK);
    CHECK_EQ_U64(test, g_calls, 1);
    CHECK(test, stepdisk_close(&g_disk));
}

static void t_a_size_that_is_too_large_breaks_the_read(ctest_t *test) {
    size_t bytes = 0;
    CHECK(test, stepdisk_open(&g_disk));
    CHECK_EQ_I64(test, append("1234"), PORTS_KFS_OK);
    stepdisk_say_longer(&g_disk, 8);
    CHECK_EQ_U64(test, size_now(), 12);
    CHECK_EQ_I64(test, read_book(&bytes), PORTS_KFS_E_IO);
    stepdisk_say_longer(&g_disk, 0);
    CHECK_EQ_I64(test, read_book(&bytes), PORTS_KFS_OK);
    CHECK_EQ_U64(test, bytes, 4);
    CHECK(test, stepdisk_close(&g_disk));
}

static void t_the_folder_is_gone_after_the_close(ctest_t *test) {
    struct stat found;
    CHECK(test, stepdisk_open(&g_disk));
    CHECK_EQ_I64(test, append("1"), PORTS_KFS_OK);
    CHECK(test, stat(g_disk.folder, &found) == 0);
    CHECK(test, stepdisk_close(&g_disk));
    CHECK(test, stat(g_disk.folder, &found) != 0);
}

CTEST_SUITE("stepdisk", {"a_call_comes_before_or_after_the_size", t_a_call_comes_before_or_after_the_size},
            {"a_failed_sync_shows_the_bytes_first", t_a_failed_sync_shows_the_bytes_first},
            {"a_size_that_is_too_large_breaks_the_read", t_a_size_that_is_too_large_breaks_the_read},
            {"the_folder_is_gone_after_the_close", t_the_folder_is_gone_after_the_close})
