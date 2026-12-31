#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>
#include <string.h>

#include "ctest/ctest.h"
#include "lib/base/core/str.h"
#include "lib/base/ports/ports.h"
#include "lib/sim/simfs/simfs.h"

enum { STORE_BYTES = 65536, FILE_SLOTS = 8, DATA_CAP = 2048, BUF_BYTES = 64, LIST_CAP = 4 };

static _Alignas(16) unsigned char first_store[STORE_BYTES];
static _Alignas(16) unsigned char second_store[STORE_BYTES];
static simfs_t first_fs;
static simfs_t second_fs;
static ports_kfs_t first_port;
static ports_kfs_t second_port;
static simfs_watch watch;

static core_str_t text_of(const char *text) {
    return core_str_from_cstr(text);
}

static bool start_disk(simfs_t *disk, unsigned char *store, ports_kfs_t *port) {
    if (simfs_storage_bytes(FILE_SLOTS, DATA_CAP) > STORE_BYTES) return false;
    if (!simfs_init(disk, (simfs_storage){store, STORE_BYTES}, FILE_SLOTS, DATA_CAP)) return false;
    *port = simfs_port(disk);
    return true;
}

static bool start_first(void) {
    memset(&watch, 0, sizeof watch);
    return start_disk(&first_fs, first_store, &first_port);
}

static ports_kfs_err_t put_file(ports_kfs_t port, const char *name, const char *text) {
    return port.ops->replace(port.ctx, text_of(name), (ports_bytes_t){text, strlen(text)}, 0644);
}

static bool file_equals(ports_kfs_t port, const char *name, const char *expected) {
    char buffer[BUF_BYTES];
    size_t got = 0;
    if (port.ops->read_all(port.ctx, text_of(name), (ports_room_t){buffer, sizeof buffer}, &got) != PORTS_KFS_OK) return false;
    return got == strlen(expected) && memcmp(buffer, expected, got) == 0;
}

static bool arm_fault(simfs_t *disk, simfs_fault_kind_t kind, uint64_t arg) {
    simfs_fault_t fault = {.kind = kind, .arg = arg};
    return simfs_fault(disk, &fault);
}

static ports_kfs_err_t call_list(ports_kfs_t port, uint32_t *count, bool *more) {
    static ports_kfs_dirent_t entries[LIST_CAP];
    return port.ops->list(port.ctx, text_of(""), (ports_kfs_page_t){entries, LIST_CAP, count, more});
}

static void t_seen_counts_only_the_six_watched_calls(ctest_t *test) {
    char buffer[BUF_BYTES];
    size_t got = 0;
    uint32_t count = 0;
    bool more = false;
    uint64_t free_bytes = 0;
    CHECK(test, start_first());
    simfs_watch_set(&first_fs, &watch);
    CHECK_EQ_I64(test, put_file(first_port, "alpha", "hello"), PORTS_KFS_OK);
    CHECK_EQ_I64(test, first_port.ops->append_sync(first_port.ctx, text_of("alpha"), "!", 1), PORTS_KFS_OK);
    CHECK_EQ_I64(test, first_port.ops->truncate(first_port.ctx, text_of("alpha"), 5), PORTS_KFS_OK);
    CHECK_EQ_I64(test, first_port.ops->read_all(first_port.ctx, text_of("alpha"), (ports_room_t){buffer, sizeof buffer}, &got), PORTS_KFS_OK);
    CHECK_EQ_I64(test, first_port.ops->read_at(first_port.ctx, text_of("alpha"), (ports_kfs_window_t){1, buffer, 3}, &got), PORTS_KFS_OK);
    CHECK_EQ_I64(test, call_list(first_port, &count, &more), PORTS_KFS_OK);
    CHECK_EQ_I64(test, first_port.ops->free_bytes(first_port.ctx, &free_bytes), PORTS_KFS_OK);
    CHECK_EQ_I64(test, first_port.ops->remove(first_port.ctx, text_of("alpha")), PORTS_KFS_OK);
    CHECK_EQ_U64(test, watch.seen, 6);
    CHECK_EQ_U64(test, watch.lists, 1);
    CHECK_EQ_U64(test, watch.removes, 1);
    CHECK(test, !watch.hit);
}

static void t_fail_kind_and_fail_at_match_each_kind(ctest_t *test) {
    char buffer[BUF_BYTES];
    size_t got = 0;
    uint32_t count = 0;
    bool more = false;
    uint64_t free_bytes = 0;
    CHECK(test, start_first());
    CHECK_EQ_I64(test, put_file(first_port, "file", "data"), PORTS_KFS_OK);
    watch = (simfs_watch){.fail_kind = SIMFS_WATCH_READ_AT, .fail_at = 2};
    simfs_watch_set(&first_fs, &watch);
    CHECK_EQ_I64(test, first_port.ops->read_all(first_port.ctx, text_of("file"), (ports_room_t){buffer, sizeof buffer}, &got), PORTS_KFS_OK);
    CHECK_EQ_I64(test, first_port.ops->read_at(first_port.ctx, text_of("file"), (ports_kfs_window_t){0, buffer, 2}, &got), PORTS_KFS_OK);
    CHECK_EQ_I64(test, first_port.ops->read_at(first_port.ctx, text_of("file"), (ports_kfs_window_t){0, buffer, 2}, &got), PORTS_KFS_E_IO);
    CHECK(test, watch.hit && watch.seen == 2);
    watch = (simfs_watch){.fail_kind = SIMFS_WATCH_LIST, .fail_at = 1};
    CHECK_EQ_I64(test, call_list(first_port, &count, &more), PORTS_KFS_E_IO);
    CHECK(test, watch.hit && watch.lists == 1 && watch.seen == 1);
    watch = (simfs_watch){.fail_kind = SIMFS_WATCH_FREE, .fail_at = 1};
    CHECK_EQ_I64(test, first_port.ops->free_bytes(first_port.ctx, &free_bytes), PORTS_KFS_E_IO);
    CHECK(test, watch.hit && watch.seen == 1);
}

static void t_lasting_fails_every_later_call_of_its_kind(ctest_t *test) {
    char buffer[BUF_BYTES];
    size_t got = 0;
    CHECK(test, start_first());
    CHECK_EQ_I64(test, put_file(first_port, "file", "data"), PORTS_KFS_OK);
    watch = (simfs_watch){.fail_kind = SIMFS_WATCH_READ_AT, .fail_at = 2, .lasting = true};
    simfs_watch_set(&first_fs, &watch);
    CHECK_EQ_I64(test, first_port.ops->read_at(first_port.ctx, text_of("file"), (ports_kfs_window_t){.buf = buffer, .cap = 2}, &got), PORTS_KFS_OK);
    CHECK(test, !watch.hit);
    CHECK_EQ_I64(test, first_port.ops->read_at(first_port.ctx, text_of("file"), (ports_kfs_window_t){.buf = buffer, .cap = 2}, &got), PORTS_KFS_E_IO);
    CHECK_EQ_I64(test, first_port.ops->read_at(first_port.ctx, text_of("file"), (ports_kfs_window_t){.buf = buffer, .cap = 2}, &got), PORTS_KFS_E_IO);
    CHECK(test, watch.hit && watch.seen == 3);
    CHECK(test, file_equals(first_port, "file", "data"));
    watch.lasting = false;
    CHECK_EQ_I64(test, first_port.ops->read_at(first_port.ctx, text_of("file"), (ports_kfs_window_t){.buf = buffer, .cap = 2}, &got), PORTS_KFS_OK);
    watch = (simfs_watch){.fail_kind = SIMFS_WATCH_READ_AT, .lasting = true};
    CHECK_EQ_I64(test, first_port.ops->read_at(first_port.ctx, text_of("file"), (ports_kfs_window_t){.buf = buffer, .cap = 2}, &got), PORTS_KFS_OK);
    CHECK(test, !watch.hit && watch.seen == 1);
}

static void t_probe_only_filters_read_all_with_null_buffer(ctest_t *test) {
    char buffer[BUF_BYTES];
    size_t got = 0;
    uint64_t free_bytes = 0;
    CHECK(test, start_first());
    CHECK_EQ_I64(test, put_file(first_port, "note", "body"), PORTS_KFS_OK);
    watch = (simfs_watch){.fail_kind = SIMFS_WATCH_ANY, .fail_at = 1, .probe_only = true};
    simfs_watch_set(&first_fs, &watch);
    CHECK_EQ_I64(test, first_port.ops->read_all(first_port.ctx, text_of("note"), (ports_room_t){buffer, sizeof buffer}, &got), PORTS_KFS_OK);
    CHECK_EQ_I64(test, first_port.ops->read_at(first_port.ctx, text_of("note"), (ports_kfs_window_t){0, NULL, 0}, &got), PORTS_KFS_OK);
    CHECK_EQ_I64(test, first_port.ops->free_bytes(first_port.ctx, &free_bytes), PORTS_KFS_OK);
    CHECK_EQ_U64(test, watch.seen, 0);
    CHECK_EQ_I64(test, first_port.ops->read_all(first_port.ctx, text_of("note"), (ports_room_t){NULL, 0}, &got), PORTS_KFS_E_IO);
    CHECK(test, watch.hit && watch.seen == 1);
}

static void t_name_len_filters_seen_and_fail_removes_only(ctest_t *test) {
    uint32_t count = 0;
    bool more = false;
    uint64_t free_bytes = 0;
    CHECK(test, start_first());
    CHECK_EQ_I64(test, put_file(first_port, "aa", "1"), PORTS_KFS_OK);
    CHECK_EQ_I64(test, put_file(first_port, "bbbb", "2"), PORTS_KFS_OK);
    watch = (simfs_watch){.fail_kind = SIMFS_WATCH_ANY, .fail_at = 1, .name_len = 4};
    simfs_watch_set(&first_fs, &watch);
    CHECK_EQ_I64(test, call_list(first_port, &count, &more), PORTS_KFS_OK);
    CHECK_EQ_I64(test, first_port.ops->free_bytes(first_port.ctx, &free_bytes), PORTS_KFS_OK);
    CHECK_EQ_I64(test, put_file(first_port, "aa", "3"), PORTS_KFS_OK);
    CHECK_EQ_U64(test, watch.seen, 0);
    CHECK_EQ_I64(test, put_file(first_port, "bbbb", "4"), PORTS_KFS_E_IO);
    CHECK(test, watch.hit && watch.seen == 1);
    watch = (simfs_watch){.fail_removes = true, .fail_lists = true, .name_len = 4};
    CHECK_EQ_I64(test, first_port.ops->remove(first_port.ctx, text_of("aa")), PORTS_KFS_OK);
    CHECK_EQ_I64(test, first_port.ops->remove(first_port.ctx, text_of("bbbb")), PORTS_KFS_E_IO);
    CHECK_EQ_I64(test, call_list(first_port, &count, &more), PORTS_KFS_E_IO);
    CHECK(test, watch.removes == 2 && watch.lists == 1 && watch.seen == 0);
}

static void t_replace_after_and_no_space_semantics(ctest_t *test) {
    CHECK(test, start_first());
    watch = (simfs_watch){.fail_kind = SIMFS_WATCH_REPLACE, .fail_at = 1, .no_space = true};
    simfs_watch_set(&first_fs, &watch);
    CHECK_EQ_I64(test, put_file(first_port, "item", "one"), PORTS_KFS_E_NO_SPACE);
    CHECK_EQ_U64(test, simfs_steps(&first_fs), 0);
    watch = (simfs_watch){.fail_kind = SIMFS_WATCH_REPLACE, .fail_at = 1, .after = true};
    CHECK_EQ_I64(test, put_file(first_port, "item", "two"), PORTS_KFS_E_IO);
    CHECK(test, watch.hit && file_equals(first_port, "item", "two"));
    watch = (simfs_watch){.fail_kind = SIMFS_WATCH_REPLACE, .fail_at = 1, .after = true, .no_space = true};
    CHECK_EQ_I64(test, put_file(first_port, "item", "three"), PORTS_KFS_E_NO_SPACE);
    CHECK(test, watch.hit && file_equals(first_port, "item", "three"));
    CHECK(test, arm_fault(&first_fs, SIMFS_FAULT_NO_SPACE, 0));
    watch = (simfs_watch){.fail_kind = SIMFS_WATCH_REPLACE, .fail_at = 1, .after = true};
    CHECK_EQ_I64(test, put_file(first_port, "item", "four"), PORTS_KFS_E_NO_SPACE);
    CHECK(test, watch.hit && file_equals(first_port, "item", "three"));
}

static void t_remove_after_and_fail_removes_semantics(ctest_t *test) {
    size_t got = 0;
    CHECK(test, start_first());
    CHECK_EQ_I64(test, put_file(first_port, "keep", "abc"), PORTS_KFS_OK);
    watch = (simfs_watch){.fail_kind = SIMFS_WATCH_REMOVE, .fail_at = 1, .no_space = true};
    simfs_watch_set(&first_fs, &watch);
    CHECK_EQ_I64(test, first_port.ops->remove(first_port.ctx, text_of("keep")), PORTS_KFS_E_IO);
    CHECK(test, file_equals(first_port, "keep", "abc"));
    watch = (simfs_watch){.fail_kind = SIMFS_WATCH_REMOVE, .fail_at = 1, .after = true, .no_space = true};
    CHECK_EQ_I64(test, first_port.ops->remove(first_port.ctx, text_of("keep")), PORTS_KFS_E_IO);
    CHECK_EQ_I64(test, first_port.ops->read_all(first_port.ctx, text_of("keep"), (ports_room_t){NULL, 0}, &got), PORTS_KFS_E_NOT_FOUND);
    watch = (simfs_watch){.fail_kind = SIMFS_WATCH_REMOVE, .fail_at = 1, .after = true};
    CHECK_EQ_I64(test, first_port.ops->remove(first_port.ctx, text_of("missing")), PORTS_KFS_E_IO);
    CHECK(test, watch.hit && watch.removes == 1 && watch.seen == 1);
    watch = (simfs_watch){.fail_kind = SIMFS_WATCH_REMOVE, .fail_at = 1, .fail_removes = true};
    CHECK_EQ_I64(test, first_port.ops->remove(first_port.ctx, text_of("missing")), PORTS_KFS_E_IO);
    CHECK(test, !watch.hit && watch.removes == 1 && watch.seen == 0);
}

static void t_list_flags_count_before_failure_and_skip_seen(ctest_t *test) {
    uint32_t count = 9;
    bool more = false;
    CHECK(test, start_first());
    watch = (simfs_watch){.fail_kind = SIMFS_WATCH_LIST, .fail_at = 1, .empty_more = true};
    simfs_watch_set(&first_fs, &watch);
    CHECK_EQ_I64(test, call_list(first_port, &count, &more), PORTS_KFS_OK);
    CHECK(test, count == 0 && more && watch.lists == 1 && watch.seen == 0 && !watch.hit);
    CHECK_EQ_I64(test, first_port.ops->list(first_port.ctx, text_of(""), (ports_kfs_page_t){NULL, 1, NULL, &more}), PORTS_KFS_E_ARG);
    CHECK_EQ_I64(test, first_port.ops->list(first_port.ctx, text_of(""), (ports_kfs_page_t){NULL, 1, &count, NULL}), PORTS_KFS_E_ARG);
    watch = (simfs_watch){.fail_kind = SIMFS_WATCH_LIST, .fail_at = 1, .fail_lists = true, .empty_more = true};
    CHECK_EQ_I64(test, call_list(first_port, &count, &more), PORTS_KFS_E_IO);
    CHECK(test, watch.lists == 1 && watch.seen == 0 && !watch.hit);
}

static void t_detaching_and_isolating_watches_between_disks(ctest_t *test) {
    uint32_t count = 0;
    bool more = false;
    CHECK(test, start_first());
    CHECK(test, start_disk(&second_fs, second_store, &second_port));
    watch = (simfs_watch){.fail_kind = SIMFS_WATCH_REPLACE, .fail_at = 1, .fail_lists = true};
    simfs_watch_set(&first_fs, &watch);
    CHECK_EQ_I64(test, put_file(second_port, "one", "ok"), PORTS_KFS_OK);
    CHECK_EQ_I64(test, call_list(second_port, &count, &more), PORTS_KFS_OK);
    CHECK_EQ_U64(test, count, 1);
    CHECK(test, !more);
    CHECK_EQ_U64(test, watch.seen + watch.lists, 0);
    simfs_watch_set(&first_fs, NULL);
    CHECK_EQ_I64(test, put_file(first_port, "one", "ok"), PORTS_KFS_OK);
    CHECK_EQ_I64(test, call_list(first_port, &count, &more), PORTS_KFS_OK);
    CHECK_EQ_U64(test, count, 1);
    CHECK(test, !watch.hit);
    CHECK_EQ_U64(test, watch.seen + watch.lists, 0);
}

static void t_dead_and_invalid_disks_leave_watch_untouched(ctest_t *test) {
    static simfs_t blank;
    uint32_t count = 0;
    bool more = false;
    memset(&blank, 0, sizeof blank);
    CHECK(test, start_first());
    simfs_watch_set(NULL, &watch);
    simfs_watch_set(&blank, &watch);
    CHECK_EQ_I64(test, simfs_port(&blank).ops->list(simfs_port(&blank).ctx, text_of(""), (ports_kfs_page_t){NULL, 1, &count, &more}), PORTS_KFS_E_ARG);
    watch = (simfs_watch){.fail_kind = SIMFS_WATCH_ANY, .fail_at = 1, .empty_more = true, .no_space = true};
    simfs_watch_set(&first_fs, &watch);
    CHECK(test, arm_fault(&first_fs, SIMFS_FAULT_DIE, 1));
    CHECK_EQ_I64(test, first_port.ops->append_sync(first_port.ctx, text_of("dead"), "x", 1), PORTS_KFS_E_IO);
    CHECK_EQ_I64(test, call_list(first_port, &count, &more), PORTS_KFS_E_IO);
    CHECK_EQ_I64(test, first_port.ops->remove(first_port.ctx, text_of("dead")), PORTS_KFS_E_IO);
    CHECK_EQ_U64(test, watch.lists + watch.removes + watch.seen, 0);
    CHECK(test, !watch.hit);
}

static void t_revive_keeps_watch_and_init_detaches_it(ctest_t *test) {
    uint32_t count = 0;
    bool more = false;
    CHECK(test, start_first());
    watch = (simfs_watch){.empty_more = true};
    simfs_watch_set(&first_fs, &watch);
    CHECK(test, arm_fault(&first_fs, SIMFS_FAULT_DIE, 1));
    CHECK_EQ_I64(test, first_port.ops->append_sync(first_port.ctx, text_of("dead"), "x", 1), PORTS_KFS_E_IO);
    CHECK(test, simfs_revive(&first_fs));
    CHECK_EQ_I64(test, call_list(first_port, &count, &more), PORTS_KFS_OK);
    CHECK_EQ_U64(test, watch.lists, 1);
    CHECK(test, more);
    CHECK(test, start_disk(&first_fs, first_store, &first_port));
    CHECK_EQ_I64(test, call_list(first_port, &count, &more), PORTS_KFS_OK);
    CHECK_EQ_U64(test, watch.lists, 1);
    CHECK(test, !more);
}

static void t_watch_runs_before_argument_checks_when_alive(ctest_t *test) {
    size_t got = 0;
    CHECK(test, start_first());
    watch = (simfs_watch){.fail_kind = SIMFS_WATCH_READ_ALL, .fail_at = 1};
    simfs_watch_set(&first_fs, &watch);
    CHECK_EQ_I64(test, first_port.ops->read_all(first_port.ctx, text_of(".bad"), (ports_room_t){NULL, 0}, NULL), PORTS_KFS_E_IO);
    CHECK(test, watch.hit && watch.seen == 1);
    watch = (simfs_watch){.fail_kind = SIMFS_WATCH_REPLACE, .fail_at = 1, .after = true};
    CHECK_EQ_I64(test, first_port.ops->replace(first_port.ctx, text_of(".bad"), (ports_bytes_t){NULL, 0}, 0644), PORTS_KFS_E_NAME);
    CHECK(test, watch.hit && watch.seen == 1);
    CHECK_EQ_I64(test, first_port.ops->read_all(first_port.ctx, text_of(".bad"), (ports_room_t){NULL, 0}, &got), PORTS_KFS_E_NAME);
}

CTEST_SUITE("simfs_watch",
            {"seen_counts_only_the_six_watched_calls", t_seen_counts_only_the_six_watched_calls},
            {"fail_kind_and_fail_at_match_each_kind", t_fail_kind_and_fail_at_match_each_kind},
            {"lasting_fails_every_later_call_of_its_kind", t_lasting_fails_every_later_call_of_its_kind},
            {"probe_only_filters_read_all_with_null_buffer", t_probe_only_filters_read_all_with_null_buffer},
            {"name_len_filters_seen_and_fail_removes_only", t_name_len_filters_seen_and_fail_removes_only},
            {"replace_after_and_no_space_semantics", t_replace_after_and_no_space_semantics},
            {"remove_after_and_fail_removes_semantics", t_remove_after_and_fail_removes_semantics},
            {"list_flags_count_before_failure_and_skip_seen", t_list_flags_count_before_failure_and_skip_seen},
            {"detaching_and_isolating_watches_between_disks", t_detaching_and_isolating_watches_between_disks},
            {"dead_and_invalid_disks_leave_watch_untouched", t_dead_and_invalid_disks_leave_watch_untouched},
            {"revive_keeps_watch_and_init_detaches_it", t_revive_keeps_watch_and_init_detaches_it},
            {"watch_runs_before_argument_checks_when_alive", t_watch_runs_before_argument_checks_when_alive})
