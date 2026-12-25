#include <errno.h>
#include <stdio.h>
#include <string.h>

#include "ctest/ctest.h"
#include "lib/drv/outstore/tests/outstore_real_kit.h"

enum {
    LIMIT_BYTES = 1048576,
    MANY_FILES = 1100,
    START_S = 1785600000,
    HOUR = 496000
};

static outstore_real mine;
static outstore_real other;
static posix_fs_sys_t memory_sys;
static posix_fs_sys_t index_sys;
static uint32_t size_calls;
static uint32_t broken_first;
static uint32_t broken_last;

static int64_t no_sync(void *context, int descriptor) {
    (void)context;
    (void)descriptor;
    return 0;
}

static int64_t broken_stat_size(void *context, int dir_fd, const char *name) {
    size_calls++;
    if (size_calls >= broken_first && size_calls <= broken_last) return -(int64_t)EIO;
    return posix_fs_sys_libc.stat_size(context, dir_fd, name);
}

static int64_t full_write(void *context, int descriptor, const void *bytes, size_t count) {
    (void)context;
    (void)descriptor;
    (void)bytes;
    (void)count;
    return -(int64_t)ENOSPC;
}

static void break_sizes(uint32_t first, uint32_t last) {
    size_calls = 0u;
    broken_first = first;
    broken_last = last;
}

static bool open_both(const char *tag) {
    memory_sys = posix_fs_sys_libc;
    memory_sys.fsync = no_sync;
    memory_sys.stat_size = broken_stat_size;
    break_sizes(0u, 0u);
    return outstore_real_begin(tag) && outstore_real_open_sys(&mine, &memory_sys, NULL) &&
           outstore_real_open(&other, LIMIT_BYTES, LIMIT_BYTES);
}

static bool close_both(void) {
    outstore_real_close(&other);
    outstore_real_close(&mine);
    return outstore_real_end();
}

static bool put_numbers(uint32_t count) {
    char word[16];
    outindex_digest digest;
    const outstore_owner owner = {.workspace = 7u, .edit = 1u, .hour = HOUR, .pinned = false};
    for (uint32_t number = 1u; number <= count; number++) {
        const int32_t len = snprintf(word, sizeof word, "%u", number);
        if (outstore_put(&mine.store, (core_str_t){word, (size_t)len}, &owner, &digest) != OUTSTORE_OK) return false;
    }
    return outstore_note(&mine.store, NULL, 0u) == OUTSTORE_OK;
}

static outstore_rc settle_mine(outstore_report *report) {
    const outstore_round round = {.now_s = START_S, .ended = NULL, .ended_count = 0u};
    return outstore_settle(&mine.store, &round, report);
}

static bool other_gets_the_lock(void) {
    if (outindex_hold(&other.index) != OUTINDEX_OK) return false;
    outindex_release(&other.index);
    return true;
}

static void t_a_page_is_read_again_under_the_lock(ctest_t *test) {
    outstore_report report;
    CHECK(test, open_both("again") && put_numbers(1u));
    break_sizes(1u, 1u);
    CHECK_EQ_I64(test, settle_mine(&report), OUTSTORE_OK);
    CHECK(test, size_calls == 2u && report.turns == 1u && mine.store.entry_count == 1u);
    CHECK(test, other_gets_the_lock());
    break_sizes(1u, 1u);
    CHECK_EQ_I64(test, outindex_hold(&other.index), OUTINDEX_OK);
    CHECK_EQ_I64(test, settle_mine(&report), OUTSTORE_BUSY);
    CHECK(test, size_calls == 1u && report.turns == 0u);
    outindex_release(&other.index);
    CHECK(test, close_both());
}

static void t_a_page_that_stays_unreadable_has_failed(ctest_t *test) {
    outstore_report report;
    CHECK(test, open_both("unread") && put_numbers(1u));
    break_sizes(1u, 2u);
    CHECK_EQ_I64(test, settle_mine(&report), OUTSTORE_FAILED);
    CHECK(test, size_calls == 2u && report.turns == 0u);
    CHECK(test, other_gets_the_lock());
    CHECK_EQ_U64(test, outstore_real_count_files(outstore_real_folder(0)), 1u);
    CHECK(test, close_both());
}

static void t_the_second_page_is_read_again(ctest_t *test) {
    outstore_report report;
    CHECK(test, open_both("second") && put_numbers(MANY_FILES));
    break_sizes(OUTSTORE_PAGE + 1u, OUTSTORE_PAGE + 1u);
    CHECK_EQ_I64(test, settle_mine(&report), OUTSTORE_OK);
    CHECK_EQ_U64(test, size_calls, MANY_FILES + 1u);
    CHECK_EQ_U64(test, mine.store.entry_count, MANY_FILES);
    CHECK(test, close_both());
}

static void t_half_a_list_is_never_used(ctest_t *test) {
    outstore_report report;
    CHECK(test, open_both("half") && put_numbers(1u));
    const ports_kfs_t files = posix_fs_port(&other.index_files);
    CHECK(test, files.ops->truncate(files.ctx, core_str_from_cstr("index"), 0u) == PORTS_KFS_OK);
    index_sys = *mine.index_files.sys;
    index_sys.write = full_write;
    mine.index_files.sys = &index_sys;
    break_sizes(1u, 1u);
    CHECK_EQ_I64(test, settle_mine(&report), OUTSTORE_NO_ROOM);
    CHECK(test, size_calls == 1u && report.turns == 0u);
    CHECK(test, close_both());
}

CTEST_SUITE("outstore_list",
            {"a_page_is_read_again_under_the_lock", t_a_page_is_read_again_under_the_lock},
            {"a_page_that_stays_unreadable_has_failed", t_a_page_that_stays_unreadable_has_failed},
            {"the_second_page_is_read_again", t_the_second_page_is_read_again},
            {"half_a_list_is_never_used", t_half_a_list_is_never_used})
