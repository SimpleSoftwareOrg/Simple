#include <stdbool.h>
#include <stdint.h>
#include <string.h>

#include "ctest/ctest.h"
#include "lib/drv/verstore/tests/verstore_kit.h"

static verbench bench;
static char copy[VERSTORE_FILE_BYTES];
static size_t copied;

static bool begin(void) {
    if (!verbench_open(&bench)) return false;
    for (size_t which = 0; which < 2u; which++) {
        if (verbench_put(&bench, which) != VERSTORE_OK) return false;
    }
    return verbench_change(&bench, 0, VERBENCH_NONE) == VERSTORE_OK && verbench_change(&bench, 1, 0) == VERSTORE_OK;
}

static bool read_table(void) {
    const simfs_read into = {copy, sizeof copy, &copied};
    return simfs_read_all(&bench.disk, core_str_from_cstr("versions"), &into) == PORTS_KFS_OK;
}

static verstore_rc open_with(core_str_t table) {
    if (!verbench_write(&bench, "versions", table)) return VERSTORE_OK;
    return verstore_open(&bench.store, simfs_port(&bench.disk));
}

static bool begins_with(size_t which, verstore_state state) {
    const size_t other = 1u - which;
    if (!verbench_again(&bench)) return false;
    return verbench_row(&bench, which).state == state && verbench_row(&bench, other).state == VERSTORE_WHOLE;
}

static void t_a_damaged_file_is_reported_at_the_start(ctest_t *test) {
    CHECK(test, begin() && begins_with(0, VERSTORE_WHOLE));
    CHECK(test, verbench_spoil(&bench, 0) && begins_with(0, VERSTORE_DAMAGED));
    CHECK(test, begin() && verbench_spoil(&bench, 1) && begins_with(1, VERSTORE_DAMAGED));
}

static void t_a_missing_file_is_reported_at_the_start(ctest_t *test) {
    CHECK(test, begin() && verbench_erase(&bench, 1) && begins_with(1, VERSTORE_MISSING));
    CHECK_EQ_I64(test, verbench_change(&bench, 0, VERBENCH_NONE), VERSTORE_OK);
    CHECK(test, verbench_starts(&bench, 0));
}

static void t_a_file_that_cannot_be_read_is_not_called_damaged(ctest_t *test) {
    CHECK(test, begin() && verbench_fault(&bench, SIMFS_FAULT_DIE, 1));
    CHECK_EQ_I64(test, verbench_put(&bench, 2), VERSTORE_FAILED);
    CHECK_EQ_I64(test, verstore_look(&bench.store, bench.digests[1]), VERSTORE_UNREAD);
    CHECK(test, simfs_revive(&bench.disk) && verbench_row(&bench, 1).state == VERSTORE_UNREAD);
    CHECK_EQ_I64(test, verstore_look(&bench.store, bench.digests[1]), VERSTORE_WHOLE);
    CHECK_EQ_I64(test, verbench_row(&bench, 1).state, VERSTORE_WHOLE);
}

static void t_a_damaged_table_closes_the_store(ctest_t *test) {
    uint64_t before;
    CHECK(test, begin() && read_table());
    before = simfs_steps(&bench.disk);
    for (size_t place = 0; place < copied; place++) {
        copy[place] ^= 1;
        CHECK_EQ_I64(test, open_with((core_str_t){copy, copied}), VERSTORE_DAMAGED_TABLE);
        copy[place] ^= 1;
        CHECK_EQ_I64(test, open_with((core_str_t){copy, place}), VERSTORE_DAMAGED_TABLE);
    }
    CHECK_EQ_U64(test, simfs_steps(&bench.disk) - before, copied * 8u);
    CHECK_EQ_I64(test, verbench_change(&bench, 0, 1), VERSTORE_CLOSED);
    CHECK_EQ_I64(test, open_with((core_str_t){copy, copied}), VERSTORE_OK);
    CHECK(test, verbench_starts(&bench, 1));
}

static void t_a_table_older_than_the_journal_closes_the_store(ctest_t *test) {
    CHECK(test, begin() && read_table() && verbench_change(&bench, 0, 1) == VERSTORE_OK);
    CHECK_EQ_I64(test, open_with((core_str_t){copy, copied}), VERSTORE_DAMAGED_TABLE);
    CHECK_EQ_I64(test, verbench_put(&bench, 2), VERSTORE_CLOSED);
    CHECK_EQ_I64(test, simfs_remove(&bench.disk, core_str_from_cstr("versions")), PORTS_KFS_OK);
    CHECK_EQ_I64(test, verstore_open(&bench.store, simfs_port(&bench.disk)), VERSTORE_DAMAGED_TABLE);
    CHECK_EQ_I64(test, simfs_remove(&bench.disk, core_str_from_cstr("journal")), PORTS_KFS_OK);
    CHECK(test, verbench_again(&bench) && verbench_change(&bench, 1, 0) == VERSTORE_OK && verbench_starts(&bench, 1));
}

static void t_a_table_that_cannot_be_read_is_not_called_damaged(ctest_t *test) {
    CHECK(test, begin() && verbench_fault(&bench, SIMFS_FAULT_DIE, 1));
    CHECK_EQ_I64(test, verbench_change(&bench, 0, 1), VERSTORE_FAILED);
    CHECK_EQ_I64(test, verstore_open(&bench.store, simfs_port(&bench.disk)), VERSTORE_FAILED);
    CHECK(test, simfs_revive(&bench.disk) && verbench_again(&bench) && verbench_starts(&bench, 1));
}

static bool forged(const char *head, size_t rest) {
    static char text[VERSTORE_FILE_BYTES];
    const size_t start = strlen(head);
    memset(text, '0', sizeof text);
    memcpy(text, head, start);
    return verbench_forge(&bench, (core_str_t){text, start + rest}) &&
           verstore_open(&bench.store, simfs_port(&bench.disk)) == VERSTORE_OK;
}

typedef struct forgery {
    const char *head;
    size_t rest;
    bool good;
} forgery;

static void t_a_sealed_table_with_wrong_numbers_is_damaged(ctest_t *test) {
    static const forgery tries[] = {{"versions 1 0 0 0 0\n", 0, true},
                                    {"versions 1 0 0 0 9\n", 9, true},
                                    {"versions 1 0 0 0 9\n", 8, false},
                                    {"versions 1 0 0 0 9\n", 10, false},
                                    {"versions 2 0 0 0 0\n", 0, false},
                                    {"versions 1 0 0 0\n", 0, false},
                                    {"versions 1 0 0 0 0", 0, false},
                                    {"versions 1 x 0 0 0\n", 0, false},
                                    {"versions 1 0 0 256 0\n", 256, true},
                                    {"versions 1 0 0 257 0\n", 257, false},
                                    {"versions 1 0 0 0 28672\n", 28672, true},
                                    {"versions 1 0 0 0 28673\n", 28673, false},
                                    {"versions 1 0 252695124297391119 256 1\n", 0, false}};
    CHECK(test, verbench_open(&bench));
    for (size_t index = 0; index < sizeof tries / sizeof tries[0]; index++) {
        CHECK_EQ_I64(test, forged(tries[index].head, tries[index].rest), tries[index].good);
    }
}

static void t_a_sealed_table_with_a_wrong_row_is_damaged(ctest_t *test) {
    static const char good[] = "versions 1 0 1 0 0\ncurrent 0000000000000000000000000000000000000000000000000000000000000000\n";
    static const size_t places[] = {19, 27, sizeof good - 2u};
    char row[sizeof good];
    CHECK(test, verbench_open(&bench) && forged(good, 0));
    for (size_t index = 0; index < sizeof places / sizeof places[0]; index++) {
        memcpy(row, good, sizeof row);
        row[places[index]] = 'A';
        CHECK(test, !forged(row, 0));
    }
}

static void t_a_sealed_table_with_too_many_rows_is_damaged(ctest_t *test) {
    enum { ROW = 73, HEAD = 21, ROWS = VERSTORE_VERSIONS + 1 };
    static char text[HEAD + ROWS * ROW + 1];
    memset(text, '0', sizeof text - 1u);
    memcpy(text, "versions 1 0 129 0 0\n", HEAD);
    for (size_t row = 0; row < ROWS; row++) {
        memcpy(text + HEAD + row * ROW, "kept    ", 8);
        text[HEAD + row * ROW + ROW - 1u] = '\n';
    }
    CHECK(test, verbench_open(&bench) && !forged(text, 0));
    memcpy(text, "versions 1 0 128 0 0\n", HEAD);
    text[HEAD + VERSTORE_VERSIONS * ROW] = '\0';
    CHECK(test, forged(text, 0));
}

static void t_a_table_file_that_is_too_long_is_damaged(ctest_t *test) {
    static char text[VERSTORE_FILE_BYTES + 1];
    CHECK(test, verbench_open(&bench));
    CHECK_EQ_I64(test, open_with((core_str_t){text, sizeof text}), VERSTORE_DAMAGED_TABLE);
}

CTEST_SUITE("verstore_damage", {"a_damaged_file_is_reported_at_the_start", t_a_damaged_file_is_reported_at_the_start},
            {"a_missing_file_is_reported_at_the_start", t_a_missing_file_is_reported_at_the_start},
            {"a_file_that_cannot_be_read_is_not_called_damaged", t_a_file_that_cannot_be_read_is_not_called_damaged},
            {"a_damaged_table_closes_the_store", t_a_damaged_table_closes_the_store},
            {"a_table_older_than_the_journal_closes_the_store", t_a_table_older_than_the_journal_closes_the_store},
            {"a_table_that_cannot_be_read_is_not_called_damaged", t_a_table_that_cannot_be_read_is_not_called_damaged},
            {"a_sealed_table_with_wrong_numbers_is_damaged", t_a_sealed_table_with_wrong_numbers_is_damaged},
            {"a_sealed_table_with_a_wrong_row_is_damaged", t_a_sealed_table_with_a_wrong_row_is_damaged},
            {"a_sealed_table_with_too_many_rows_is_damaged", t_a_sealed_table_with_too_many_rows_is_damaged},
            {"a_table_file_that_is_too_long_is_damaged", t_a_table_file_that_is_too_long_is_damaged})
