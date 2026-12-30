#include <stdbool.h>
#include <stdint.h>
#include <string.h>

#include "ctest/ctest.h"
#include "lib/drv/verstore/tests/verstore_kit.h"

enum { OWNER_MODE = 0700, PUT_STEPS = 4, LOOSE_FILES = 35 };

static verbench bench;

static void t_a_file_is_stored_once_under_its_digest(ctest_t *test) {
    char text[VERSTORE_ROW_BYTES];
    uint64_t before;
    uint16_t mode = 0;
    CHECK(test, verbench_open(&bench));
    for (size_t which = 0; which < VERBENCH_PROGRAMS; which++) {
        before = simfs_steps(&bench.disk);
        CHECK_EQ_I64(test, verstore_look(&bench.store, bench.digests[which]), VERSTORE_MISSING);
        CHECK_EQ_I64(test, verbench_put(&bench, which), VERSTORE_OK);
        CHECK_EQ_U64(test, simfs_steps(&bench.disk) - before, PUT_STEPS);
        CHECK_EQ_I64(test, verbench_put(&bench, which), VERSTORE_OK);
        CHECK_EQ_U64(test, simfs_steps(&bench.disk) - before, PUT_STEPS);
        CHECK_EQ_I64(test, verstore_look(&bench.store, bench.digests[which]), VERSTORE_WHOLE);
        CHECK(test, simfs_mode(&bench.disk, verbench_name(&bench, which, text), &mode) && mode == OWNER_MODE);
    }
}

static void t_other_bytes_than_the_digest_are_not_stored(ctest_t *test) {
    CHECK(test, verbench_open(&bench));
    CHECK_EQ_I64(test, verstore_put(&bench.store, bench.digests[0], verbench_program(&bench, 1)), VERSTORE_NOT_WHOLE);
    CHECK_EQ_U64(test, simfs_steps(&bench.disk), 0);
}

static void t_a_damaged_file_is_written_again(ctest_t *test) {
    CHECK(test, verbench_open(&bench) && verbench_put(&bench, 1) == VERSTORE_OK && verbench_change(&bench, 1, 0) == VERSTORE_OK);
    CHECK(test, verbench_spoil(&bench, 1) && verbench_again(&bench));
    CHECK_EQ_I64(test, verbench_row(&bench, 1).state, VERSTORE_DAMAGED);
    CHECK_EQ_I64(test, verbench_put(&bench, 1), VERSTORE_OK);
    CHECK_EQ_I64(test, verbench_row(&bench, 1).state, VERSTORE_WHOLE);
    CHECK(test, verbench_starts(&bench, 1));
}

static void t_a_full_or_broken_disk_is_said(ctest_t *test) {
    CHECK(test, verbench_open(&bench) && verbench_fault(&bench, SIMFS_FAULT_NO_SPACE, 1));
    CHECK_EQ_I64(test, verbench_put(&bench, 1), VERSTORE_NO_ROOM);
    CHECK(test, verbench_fault(&bench, SIMFS_FAULT_NONE, 0) && verbench_fault(&bench, SIMFS_FAULT_FSYNC_IO, 1));
    CHECK_EQ_I64(test, verbench_put(&bench, 1), VERSTORE_FAILED);
    CHECK_EQ_I64(test, verstore_look(&bench.store, bench.digests[1]), VERSTORE_MISSING);
}

static void t_a_file_is_read_back_after_the_write(ctest_t *test) {
    const core_str_t bytes = {bench.store.work, 900};
    CHECK(test, verbench_open(&bench) && verbench_spoil(&bench, 0));
    memcpy(bench.store.work, bench.programs[0], bytes.len);
    CHECK_EQ_I64(test, verstore_put(&bench.store, bench.digests[0], bytes), VERSTORE_NOT_WHOLE);
    CHECK_EQ_I64(test, verbench_put(&bench, 0), VERSTORE_OK);
}

static void t_a_file_the_table_names_is_not_deleted(ctest_t *test) {
    CHECK(test, verbench_open(&bench));
    for (size_t which = 0; which < 3u; which++) CHECK_EQ_I64(test, verbench_put(&bench, which), VERSTORE_OK);
    CHECK_EQ_I64(test, verbench_change(&bench, 1, 0), VERSTORE_OK);
    CHECK_EQ_I64(test, verstore_remove(&bench.store, bench.digests[1]), VERSTORE_NAMED);
    CHECK_EQ_I64(test, verstore_remove(&bench.store, bench.digests[0]), VERSTORE_NAMED);
    CHECK_EQ_I64(test, verstore_look(&bench.store, bench.digests[0]), VERSTORE_WHOLE);
    CHECK_EQ_I64(test, verstore_look(&bench.store, bench.digests[1]), VERSTORE_WHOLE);
    CHECK_EQ_I64(test, verstore_remove(&bench.store, bench.digests[2]), VERSTORE_OK);
    CHECK_EQ_I64(test, verstore_look(&bench.store, bench.digests[2]), VERSTORE_MISSING);
    CHECK_EQ_I64(test, verstore_remove(&bench.store, bench.digests[2]), VERSTORE_ABSENT);
    CHECK_EQ_I64(test, verbench_change(&bench, 1, VERBENCH_NONE), VERSTORE_OK);
    CHECK_EQ_I64(test, verstore_remove(&bench.store, bench.digests[0]), VERSTORE_OK);
}

static void t_the_table_on_disk_decides_what_is_deleted(ctest_t *test) {
    static verstore other;
    static verstore first;
    CHECK(test, verbench_open(&bench) && verbench_put(&bench, 0) == VERSTORE_OK && verbench_put(&bench, 1) == VERSTORE_OK);
    CHECK_EQ_I64(test, verbench_change(&bench, 0, VERBENCH_NONE), VERSTORE_OK);
    CHECK_EQ_I64(test, verstore_open(&other, simfs_port(&bench.disk)), VERSTORE_OK);
    first = bench.store;
    CHECK_EQ_I64(test, verbench_change(&bench, 1, 0), VERSTORE_OK);
    CHECK_EQ_I64(test, verstore_remove(&other, bench.digests[1]), VERSTORE_FAILED);
    CHECK_EQ_I64(test, verstore_remove(&other, bench.digests[1]), VERSTORE_CLOSED);
    first.book.count = 0;
    CHECK(test, verbench_open(&bench) && verbench_put(&bench, 0) == VERSTORE_OK);
    CHECK_EQ_I64(test, verbench_change(&bench, 0, VERBENCH_NONE), VERSTORE_OK);
    CHECK_EQ_I64(test, verstore_remove(&first, bench.digests[0]), VERSTORE_NAMED);
}

static bool put_loose(uint8_t mark) {
    static const char byte = 'x';
    char text[VERSTORE_ROW_BYTES];
    verstore_version row = {.digest = {mark}};
    const size_t end = verstore_row(text, &row) - 1u;
    text[end] = '\0';
    return verbench_write(&bench, text + end - 2u * SHA256_BYTES, (core_str_t){&byte, 1});
}

static bool is_row(size_t index, const verstore_version *row) {
    const verstore_version *found = &bench.rows[index];
    return found->role == row->role && found->state == row->state && found->bytes == row->bytes && found->digest[0] == row->digest[0];
}

static bool put_many_loose(void) {
    if (!verbench_open(&bench) || verbench_put(&bench, 0) != VERSTORE_OK || verbench_change(&bench, 0, 1) != VERSTORE_OK) return false;
    for (uint8_t mark = 1; mark <= LOOSE_FILES; mark++) {
        if (!put_loose(mark)) return false;
    }
    return true;
}

static void t_the_status_shows_named_and_loose_files(ctest_t *test) {
    size_t count = 0;
    CHECK(test, put_many_loose());
    CHECK_EQ_I64(test, verstore_status(&bench.store, bench.rows, VERBENCH_FILES, &count), VERSTORE_OK);
    CHECK_EQ_U64(test, count, 2 + LOOSE_FILES);
    CHECK(test, is_row(0, &(verstore_version){{bench.digests[0][0]}, 900, VERSTORE_CURRENT, VERSTORE_WHOLE}));
    CHECK(test, is_row(1, &(verstore_version){{bench.digests[1][0]}, 0, VERSTORE_KEPT, VERSTORE_MISSING}));
    for (uint8_t mark = 1; mark <= LOOSE_FILES; mark++) {
        CHECK(test, is_row(mark + 1u, &(verstore_version){{mark}, 1, VERSTORE_LOOSE, VERSTORE_UNREAD}));
    }
}

static void t_a_short_list_of_rows_is_not_overrun(ctest_t *test) {
    char text[VERSTORE_ROW_BYTES + 1];
    size_t count = 0;
    CHECK(test, put_many_loose());
    memset(bench.rows, 0, sizeof bench.rows);
    CHECK_EQ_I64(test, verstore_status(&bench.store, bench.rows, 1, &count), VERSTORE_OK);
    CHECK(test, count == 2u + LOOSE_FILES && bench.rows[0].bytes == 900u);
    text[verstore_row(text, &bench.rows[1])] = '\0';
    CHECK_EQ_STR(test, text, "loose unread 0 0000000000000000000000000000000000000000000000000000000000000000\n");
}

static void t_the_longest_row_fits(ctest_t *test) {
    char text[VERSTORE_ROW_BYTES];
    const verstore_version row = {.bytes = UINT64_MAX, .role = VERSTORE_CURRENT, .state = VERSTORE_MISSING};
    const core_str_t made = {text, verstore_row(text, &row)};
    CHECK(test, core_str_starts_with(made, core_str_from_cstr("current missing 18446744073709551615 00")) && text[made.len - 1u] == '\n');
}

static void t_names_that_are_no_digest_are_not_shown(ctest_t *test) {
    char name[2 * SHA256_BYTES + 1];
    size_t count = 0;
    memset(name, 'A', sizeof name - 1u);
    name[sizeof name - 1u] = '\0';
    CHECK(test, verbench_open(&bench) && verbench_write(&bench, name, core_str_from_cstr("x")));
    CHECK(test, verbench_write(&bench, "notes", core_str_from_cstr("x")));
    name[0] = 'g';
    CHECK(test, verbench_write(&bench, name, core_str_from_cstr("x")));
    CHECK_EQ_I64(test, verstore_status(&bench.store, bench.rows, VERBENCH_FILES, &count), VERSTORE_OK);
    CHECK_EQ_U64(test, count, 0);
}

CTEST_SUITE("verstore_files", {"a_file_is_stored_once_under_its_digest", t_a_file_is_stored_once_under_its_digest},
            {"other_bytes_than_the_digest_are_not_stored", t_other_bytes_than_the_digest_are_not_stored},
            {"a_damaged_file_is_written_again", t_a_damaged_file_is_written_again},
            {"a_full_or_broken_disk_is_said", t_a_full_or_broken_disk_is_said},
            {"a_file_is_read_back_after_the_write", t_a_file_is_read_back_after_the_write},
            {"a_file_the_table_names_is_not_deleted", t_a_file_the_table_names_is_not_deleted},
            {"the_table_on_disk_decides_what_is_deleted", t_the_table_on_disk_decides_what_is_deleted},
            {"the_status_shows_named_and_loose_files", t_the_status_shows_named_and_loose_files},
            {"a_short_list_of_rows_is_not_overrun", t_a_short_list_of_rows_is_not_overrun},
            {"the_longest_row_fits", t_the_longest_row_fits},
            {"names_that_are_no_digest_are_not_shown", t_names_that_are_no_digest_are_not_shown})
