#include <stdbool.h>
#include <stdint.h>
#include <string.h>

#include "ctest/ctest.h"
#include "lib/base/core/buf.h"
#include "lib/drv/verstore/tests/verstore_kit.h"

enum { LONG_TAIL = 600, ROWS_BYTES = 256 };

typedef struct loss {
    const char *journal;
    verstore_rc said;
} loss;

static verbench bench;

static bool begin(size_t changes) {
    if (!verbench_open(&bench) || verbench_put(&bench, 0) != VERSTORE_OK || verbench_put(&bench, 1) != VERSTORE_OK) return false;
    for (size_t index = 0; index < changes; index++) {
        if (verbench_change(&bench, index % 2u, VERBENCH_NONE) != VERSTORE_OK) return false;
    }
    return true;
}

static bool lose(const char *name) {
    return simfs_remove(&bench.disk, core_str_from_cstr(name)) == PORTS_KFS_OK;
}

static bool has_file(const char *name) {
    uint16_t mode = 0;
    return simfs_mode(&bench.disk, core_str_from_cstr(name), &mode);
}

static verstore_rc again(void) {
    return verstore_open(&bench.store, simfs_port(&bench.disk));
}

static verstore_rc refuse(void) {
    const verstore_note note = {.act = VERSTORE_BAR};
    return verstore_refuse(&bench.store, &note);
}

static bool is_closed(void) {
    size_t count = 0;
    return verbench_put(&bench, 2) == VERSTORE_CLOSED && verbench_change(&bench, 0, VERBENCH_NONE) == VERSTORE_CLOSED &&
           refuse() == VERSTORE_CLOSED && verstore_remove(&bench.store, bench.digests[0]) == VERSTORE_CLOSED &&
           verstore_status(&bench.store, bench.rows, VERBENCH_FILES, &count) == VERSTORE_CLOSED;
}

static bool is_said_and_closed(void) {
    return again() == VERSTORE_DAMAGED_TABLE && is_closed() && !has_file("versions");
}

static bool damage_journal(void) {
    static char tail[LONG_TAIL];
    return verbench_write(&bench, "journal", (core_str_t){tail, sizeof tail});
}

static bool holds_only_refusals(void) {
    return begin(0) && refuse() == VERSTORE_OK && refuse() == VERSTORE_OK && verbench_lines(&bench, "0 ") == 2u;
}

static void t_a_table_that_is_gone_is_no_new_store(ctest_t *test) {
    CHECK(test, begin(1) && lose("versions"));
    CHECK(test, is_said_and_closed());
    CHECK_EQ_U64(test, verbench_lines(&bench, ""), 1);
    CHECK(test, damage_journal());
    CHECK(test, is_said_and_closed());
    CHECK(test, holds_only_refusals());
    CHECK_EQ_I64(test, again(), VERSTORE_OK);
    CHECK_EQ_I64(test, verbench_change(&bench, 0, VERBENCH_NONE), VERSTORE_OK);
    CHECK_EQ_U64(test, verbench_lines(&bench, ""), 3);
}

static void t_the_last_line_says_that_there_was_a_table(ctest_t *test) {
    static const loss losses[] = {{"", VERSTORE_OK},
                                  {"0 5 bar refused 7 - \n", VERSTORE_OK},
                                  {"0 5 bar refused 7 - \n0 6 ba", VERSTORE_OK},
                                  {"0", VERSTORE_OK},
                                  {"0 5 bar refused 7 - \n1 6 bar done 7 - \n", VERSTORE_DAMAGED_TABLE},
                                  {"0 5 bar refused 7 - \n1 6 ba", VERSTORE_DAMAGED_TABLE},
                                  {"0 5 bar refused 7 - \n9", VERSTORE_DAMAGED_TABLE},
                                  {"1 6 ba", VERSTORE_DAMAGED_TABLE},
                                  {"x 1 change done\n", VERSTORE_DAMAGED_TABLE},
                                  {"\n", VERSTORE_DAMAGED_TABLE}};
    for (size_t index = 0; index < sizeof losses / sizeof losses[0]; index++) {
        const loss *row = &losses[index];
        CHECK(test, begin(0) && verbench_write(&bench, "journal", core_str_from_cstr(row->journal)));
        CHECK_EQ_I64(test, again(), row->said);
        CHECK(test, row->said == VERSTORE_OK ? refuse() == VERSTORE_OK : is_closed());
        if (row->said != VERSTORE_OK) CHECK_EQ_STR(test, verbench_journal(&bench), row->journal);
    }
}

static void t_a_journal_that_is_gone_is_said(ctest_t *test) {
    CHECK(test, begin(1) && lose("journal"));
    CHECK_EQ_I64(test, again(), VERSTORE_OK);
    CHECK(test, !verstore_line_waits(&bench.store) && verbench_lines(&bench, "1 1001 change done 7 ") == 1u);
    CHECK_EQ_I64(test, verbench_change(&bench, 1, VERBENCH_NONE), VERSTORE_OK);
    CHECK(test, lose("journal"));
    CHECK_EQ_I64(test, again(), VERSTORE_OK);
    CHECK(test, verstore_line_waits(&bench.store) && verbench_starts(&bench, 1));
    CHECK_EQ_I64(test, verbench_change(&bench, 0, VERBENCH_NONE), VERSTORE_DAMAGED_JOURNAL);
    CHECK_EQ_I64(test, refuse(), VERSTORE_DAMAGED_JOURNAL);
    CHECK(test, verbench_starts(&bench, 1) && !has_file("journal"));
    CHECK_EQ_I64(test, verstore_look(&bench.store, bench.digests[0]), VERSTORE_WHOLE);
}

static void t_a_journal_that_lost_its_last_lines_is_said(ctest_t *test) {
    static char lines[VERBENCH_JOURNAL];
    size_t line;
    CHECK(test, begin(3));
    memcpy(lines, verbench_journal(&bench), sizeof lines);
    line = strcspn(lines, "\n") + 1u;
    CHECK(test, verbench_write(&bench, "journal", (core_str_t){lines, 2u * line}) && again() == VERSTORE_OK);
    CHECK_EQ_STR(test, verbench_journal(&bench), lines);
    for (size_t kept = 0; kept < 2u; kept++) {
        CHECK(test, verbench_write(&bench, "journal", (core_str_t){lines, kept * line}) && again() == VERSTORE_OK);
        CHECK_EQ_I64(test, verbench_change(&bench, 1, VERBENCH_NONE), VERSTORE_DAMAGED_JOURNAL);
        CHECK(test, verbench_starts(&bench, 0) && verbench_lines(&bench, "") == kept);
    }
}

static void t_only_files_of_versions_is_a_new_store(ctest_t *test) {
    CHECK(test, begin(0) && !has_file("versions") && !has_file("journal"));
    CHECK_EQ_I64(test, again(), VERSTORE_OK);
    CHECK(test, verstore_text(&bench.store).len == 0u && !verstore_line_waits(&bench.store));
    CHECK(test, verbench_row(&bench, 0).role == VERSTORE_LOOSE && verbench_row(&bench, 0).bytes == 900u);
    CHECK_EQ_I64(test, verbench_change(&bench, 0, VERBENCH_NONE), VERSTORE_OK);
    CHECK(test, verbench_again(&bench) && verbench_starts(&bench, 0));
}

static bool fail_at_cut_off_line(size_t changes) {
    if (!begin(changes) || !verbench_fault(&bench, SIMFS_FAULT_TORN_APPEND, 3) || refuse() != VERSTORE_FAILED) return false;
    return verbench_fault(&bench, SIMFS_FAULT_FSYNC_IO, 1);
}

static void t_a_journal_that_the_disk_fails_on_is_not_called_damaged(ctest_t *test) {
    CHECK(test, fail_at_cut_off_line(0));
    CHECK_EQ_I64(test, again(), VERSTORE_FAILED);
    CHECK(test, is_closed());
    CHECK_EQ_I64(test, again(), VERSTORE_OK);
    CHECK_EQ_I64(test, refuse(), VERSTORE_OK);
    CHECK(test, fail_at_cut_off_line(1));
    CHECK_EQ_I64(test, again(), VERSTORE_OK);
    CHECK(test, verbench_starts(&bench, 0) && verstore_line_waits(&bench.store));
}

static verstore_rc change_to(const verstore_version versions[2]) {
    const verstore_note note = verbench_note(&bench, VERSTORE_CHANGE, VERBENCH_NONE);
    return verstore_change(&bench.store, &note, &(verstore_table){core_str_from_cstr("two"), versions, 2});
}

static bool forge_two(const char *second) {
    char rows[ROWS_BYTES];
    char name[VERSTORE_ROW_BYTES];
    core_buf_t into;
    (void)core_buf_init(&into, rows, sizeof rows);
    core_buf_put_str(&into, core_str_from_cstr("versions 1 1 2 0 0\ncurrent "));
    core_buf_put_str(&into, verbench_name(&bench, 0, name));
    core_buf_put_str(&into, core_str_from_cstr(second));
    core_buf_put_str(&into, verbench_name(&bench, 1, name));
    core_buf_put_char(&into, '\n');
    return verbench_forge(&bench, (core_str_t){rows, core_buf_len(&into)});
}

static void t_two_current_versions_are_refused(ctest_t *test) {
    verstore_version versions[2] = {{.role = VERSTORE_CURRENT}, {.role = VERSTORE_CURRENT}};
    CHECK(test, begin(0));
    memcpy(versions[0].digest, bench.digests[0], SHA256_BYTES);
    memcpy(versions[1].digest, bench.digests[1], SHA256_BYTES);
    CHECK_EQ_I64(test, change_to(versions), VERSTORE_ARGUMENT);
    CHECK_EQ_U64(test, verbench_lines(&bench, "0 1001 change argument 7 - "), 1);
    CHECK(test, !has_file("versions") && begin(1));
    CHECK_EQ_I64(test, change_to(versions), VERSTORE_ARGUMENT);
    CHECK(test, verbench_again(&bench) && verbench_starts(&bench, 0));
    versions[1].role = VERSTORE_KEPT;
    CHECK_EQ_I64(test, change_to(versions), VERSTORE_OK);
}

static void t_two_current_versions_on_disk_are_damage(ctest_t *test) {
    CHECK(test, begin(1) && forge_two("\nkept    "));
    CHECK_EQ_I64(test, again(), VERSTORE_OK);
    CHECK(test, forge_two("\ncurrent "));
    CHECK_EQ_I64(test, again(), VERSTORE_DAMAGED_TABLE);
    CHECK(test, is_closed());
}

CTEST_SUITE("verstore_loss", {"a_table_that_is_gone_is_no_new_store", t_a_table_that_is_gone_is_no_new_store},
            {"the_last_line_says_that_there_was_a_table", t_the_last_line_says_that_there_was_a_table},
            {"a_journal_that_is_gone_is_said", t_a_journal_that_is_gone_is_said},
            {"a_journal_that_lost_its_last_lines_is_said", t_a_journal_that_lost_its_last_lines_is_said},
            {"only_files_of_versions_is_a_new_store", t_only_files_of_versions_is_a_new_store},
            {"a_journal_that_the_disk_fails_on_is_not_called_damaged", t_a_journal_that_the_disk_fails_on_is_not_called_damaged},
            {"two_current_versions_are_refused", t_two_current_versions_are_refused},
            {"two_current_versions_on_disk_are_damage", t_two_current_versions_on_disk_are_damage})
