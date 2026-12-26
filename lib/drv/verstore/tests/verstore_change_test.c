#include <stdbool.h>
#include <stdint.h>
#include <string.h>

#include "ctest/ctest.h"
#include "lib/drv/verstore/tests/verstore_kit.h"

enum { FULL_BOOK_HEAD = 124, FULL_BOOK_ROW = 199, FULL_BOOK = FULL_BOOK_HEAD + VERSTORE_VERSIONS * FULL_BOOK_ROW };

static verbench bench;
static char large[VERSTORE_TABLE_BYTES + 1];
static verstore_version many[VERSTORE_VERSIONS + 1];

static bool begin(void) {
    return verbench_open(&bench) && verbench_put(&bench, 0) == VERSTORE_OK && verbench_put(&bench, 1) == VERSTORE_OK &&
           verbench_change(&bench, 0, VERBENCH_NONE) == VERSTORE_OK;
}

static verstore_rc change_to(const verstore_table *table) {
    const verstore_note note = verbench_note(&bench, VERSTORE_CHANGE, VERBENCH_NONE);
    return verstore_change(&bench.store, &note, table);
}

static void t_a_new_store_is_empty(ctest_t *test) {
    CHECK(test, verbench_open(&bench) && verstore_text(&bench.store).len == 0u && !verstore_line_waits(&bench.store));
    CHECK_EQ_U64(test, verbench_current(&bench), VERBENCH_NONE);
    CHECK_EQ_U64(test, simfs_steps(&bench.disk), 0);
}

static void t_a_change_holds_after_a_new_start(ctest_t *test) {
    CHECK(test, begin() && verbench_starts(&bench, 0));
    CHECK_EQ_I64(test, verbench_change(&bench, 1, 0), VERSTORE_OK);
    CHECK(test, verbench_starts(&bench, 1) && verbench_row(&bench, 0).role == VERSTORE_KEPT);
    CHECK(test, verbench_again(&bench) && verbench_starts(&bench, 1));
    CHECK(test, verbench_row(&bench, 0).role == VERSTORE_KEPT && verbench_row(&bench, 0).state == VERSTORE_WHOLE);
    CHECK_EQ_U64(test, verbench_row(&bench, 0).bytes, 900);
}

static void t_a_version_whose_file_is_not_whole_does_not_become_current(ctest_t *test) {
    CHECK(test, begin());
    CHECK_EQ_I64(test, verbench_change(&bench, 2, 0), VERSTORE_NOT_WHOLE);
    CHECK(test, verbench_starts(&bench, 0) && verbench_spoil(&bench, 1));
    CHECK_EQ_I64(test, verbench_change(&bench, 1, 0), VERSTORE_NOT_WHOLE);
    CHECK(test, verbench_starts(&bench, 0) && verbench_again(&bench) && verbench_starts(&bench, 0));
    CHECK_EQ_I64(test, verbench_change(&bench, 0, 1), VERSTORE_OK);
    CHECK_EQ_I64(test, verbench_row(&bench, 1).state, VERSTORE_DAMAGED);
}

static void t_the_last_current_version_cannot_be_taken_away(ctest_t *test) {
    const verstore_version kept = {.role = VERSTORE_KEPT};
    const verstore_table table = {core_str_from_cstr("none"), &kept, 1};
    CHECK(test, verbench_open(&bench));
    CHECK_EQ_I64(test, change_to(&table), VERSTORE_OK);
    CHECK_EQ_I64(test, change_to(&(verstore_table){core_str_from_cstr("empty"), NULL, 0}), VERSTORE_OK);
    CHECK(test, begin());
    CHECK_EQ_I64(test, change_to(&table), VERSTORE_NO_CURRENT);
    CHECK_EQ_I64(test, change_to(&(verstore_table){core_str_from_cstr("empty"), NULL, 0}), VERSTORE_NO_CURRENT);
    CHECK(test, verbench_starts(&bench, 0));
}

static void t_a_version_without_a_role_is_refused(ctest_t *test) {
    verstore_version versions[2];
    CHECK(test, begin());
    versions[0] = verbench_row(&bench, 0);
    versions[1] = (verstore_version){.role = VERSTORE_LOOSE};
    CHECK_EQ_I64(test, change_to(&(verstore_table){core_str_from_cstr("x"), versions, 2}), VERSTORE_ARGUMENT);
    CHECK(test, verbench_starts(&bench, 0));
}

static void t_the_largest_table_is_kept_and_a_larger_one_refused(ctest_t *test) {
    verstore_table table = {{large, VERSTORE_TABLE_BYTES}, many, VERSTORE_VERSIONS};
    memset(large, 't', sizeof large);
    CHECK(test, begin());
    many[0] = verbench_row(&bench, 0);
    for (size_t index = 1; index <= VERSTORE_VERSIONS; index++) many[index] = (verstore_version){.digest = {index & UINT8_MAX}, .role = VERSTORE_KEPT};
    CHECK_EQ_I64(test, change_to(&table), VERSTORE_OK);
    CHECK(test, verbench_again(&bench) && core_str_eq(verstore_text(&bench.store), table.text));
    CHECK_EQ_I64(test, verstore_remove(&bench.store, many[VERSTORE_VERSIONS - 1].digest), VERSTORE_NAMED);
    table.count = VERSTORE_VERSIONS + 1;
    CHECK_EQ_I64(test, change_to(&table), VERSTORE_TOO_LARGE);
    table = (verstore_table){{large, VERSTORE_TABLE_BYTES + 1}, many, 1};
    CHECK_EQ_I64(test, change_to(&table), VERSTORE_TOO_LARGE);
    CHECK_EQ_U64(test, verstore_text(&bench.store).len, VERSTORE_TABLE_BYTES);
}

static void t_a_full_book_of_the_caller_can_still_go_back_and_bar(ctest_t *test) {
    static const verstore_act acts[] = {VERSTORE_BACK, VERSTORE_BAR};
    static char full[FULL_BOOK];
    const verstore_table table = {{full, sizeof full}, many, VERSTORE_VERSIONS};
    memset(full, 'f', sizeof full);
    CHECK(test, begin());
    for (size_t index = 1; index < VERSTORE_VERSIONS; index++) many[index] = (verstore_version){.digest = {index & UINT8_MAX}, .role = VERSTORE_KEPT};
    many[0] = verbench_row(&bench, 0);
    for (size_t index = 0; index < sizeof acts / sizeof acts[0]; index++) {
        const verstore_note note = verbench_note(&bench, acts[index], 0);
        CHECK_EQ_I64(test, verstore_change(&bench.store, &note, &table), VERSTORE_OK);
        CHECK(test, verbench_again(&bench) && core_str_eq(verstore_text(&bench.store), table.text));
    }
    CHECK(test, verbench_lines(&bench, " back done ") == 1u && verbench_lines(&bench, " bar done ") == 1u);
}

static void t_the_old_text_can_be_stored_again(ctest_t *test) {
    verstore_version version;
    CHECK(test, begin());
    version = verbench_row(&bench, 0);
    CHECK_EQ_I64(test, change_to(&(verstore_table){verstore_text(&bench.store), &version, 1}), VERSTORE_OK);
    CHECK(test, verbench_starts(&bench, 0) && verbench_again(&bench) && verbench_starts(&bench, 0));
}

static void t_a_failed_write_leaves_the_old_version(ctest_t *test) {
    CHECK(test, begin() && verbench_fault(&bench, SIMFS_FAULT_RENAME_IO, 1));
    CHECK_EQ_I64(test, verbench_change(&bench, 1, 0), VERSTORE_FAILED);
    CHECK(test, verbench_starts(&bench, 0));
    CHECK_EQ_I64(test, verbench_change(&bench, 1, 0), VERSTORE_OK);
    CHECK(test, verbench_starts(&bench, 1) && verbench_again(&bench) && verbench_starts(&bench, 1));
}

static void t_a_write_with_an_unknown_end_closes_the_store(ctest_t *test) {
    const verstore_note note = {.act = VERSTORE_BAR};
    size_t count = 1;
    CHECK(test, begin() && verbench_fault(&bench, SIMFS_FAULT_CRASH, 4));
    CHECK_EQ_I64(test, verbench_change(&bench, 1, 0), VERSTORE_FAILED);
    CHECK_EQ_I64(test, verbench_change(&bench, 1, 0), VERSTORE_CLOSED);
    CHECK_EQ_I64(test, verstore_refuse(&bench.store, &note), VERSTORE_CLOSED);
    CHECK_EQ_I64(test, verbench_put(&bench, 2), VERSTORE_CLOSED);
    CHECK_EQ_I64(test, verstore_remove(&bench.store, bench.digests[2]), VERSTORE_CLOSED);
    CHECK_EQ_I64(test, verstore_look(&bench.store, bench.digests[0]), VERSTORE_UNREAD);
    CHECK(test, verstore_status(&bench.store, bench.rows, VERBENCH_FILES, &count) == VERSTORE_CLOSED && count == 0u);
    CHECK(test, verstore_text(&bench.store).len == 0u && !verstore_line_waits(&bench.store));
    CHECK(test, verbench_again(&bench) && verbench_starts(&bench, 1) && verbench_lines(&bench, " change done ") == 2u);
    CHECK_EQ_U64(test, verbench_lines(&bench, ""), 2);
}

CTEST_SUITE("verstore_change", {"a_new_store_is_empty", t_a_new_store_is_empty},
            {"a_change_holds_after_a_new_start", t_a_change_holds_after_a_new_start},
            {"a_version_whose_file_is_not_whole_does_not_become_current", t_a_version_whose_file_is_not_whole_does_not_become_current},
            {"the_last_current_version_cannot_be_taken_away", t_the_last_current_version_cannot_be_taken_away},
            {"a_version_without_a_role_is_refused", t_a_version_without_a_role_is_refused},
            {"the_largest_table_is_kept_and_a_larger_one_refused", t_the_largest_table_is_kept_and_a_larger_one_refused},
            {"a_full_book_of_the_caller_can_still_go_back_and_bar", t_a_full_book_of_the_caller_can_still_go_back_and_bar},
            {"the_old_text_can_be_stored_again", t_the_old_text_can_be_stored_again},
            {"a_failed_write_leaves_the_old_version", t_a_failed_write_leaves_the_old_version},
            {"a_write_with_an_unknown_end_closes_the_store", t_a_write_with_an_unknown_end_closes_the_store})
