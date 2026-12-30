#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>
#include <string.h>

#include "ctest/ctest.h"
#include "lib/fmt/testrows/tests/testrows_kit.h"

enum { LINE_BYTES = 1024, FILE_RED = 6, FILE_PLAIN = 8, FILE_MACRO = 9, FILE_HEADER = 10 };

static char all_rows[TESTROWS_KIT_WHOLE];
static char kept_rows[TESTROWS_KIT_WHOLE];

static const char *line_of(core_str_t *rest, char *into) {
    core_str_t line;
    core_str_t after;
    size_t length;
    (void)core_str_split_once(*rest, core_str_from_cstr("\n"), &line, &after);
    *rest = after;
    length = line.len < LINE_BYTES ? line.len : LINE_BYTES - 1u;
    if (length > 0u) {
        memcpy(into, line.ptr, length);
    }
    into[length] = '\0';
    return into;
}

static void t_every_file_gives_its_rows(ctest_t *test) {
    static char got[LINE_BYTES];
    static char wanted[LINE_BYTES];
    core_buf_t into;
    core_str_t rest = testrows_kit_wanted();
    core_str_t rows;
    CHECK(test, core_buf_init(&into, all_rows, sizeof all_rows));
    for (size_t number = 0; number < TESTROWS_KIT_FILES; number++) {
        testrows_kit_file file = testrows_kit_file_at(number);
        core_buf_put_str(&into, core_str_from_cstr("== "));
        core_buf_put_str(&into, core_str_from_cstr(file.name));
        core_buf_put_char(&into, '\n');
        testrows_kit_put(&into, file.form, file.text, TESTROWS_KIT_WHOLE);
    }
    rows = core_buf_str(&into);
    CHECK_EQ_U64(test, rows.len, rest.len);
    while (rows.len > 0u || rest.len > 0u) {
        const char *first = line_of(&rows, got);
        CHECK_EQ_STR(test, first, line_of(&rest, wanted));
    }
}

static void t_pieces_change_nothing(ctest_t *test) {
    static const size_t sizes[] = {1, 2, 7, TESTROWS_KIT_PIECE};
    for (size_t number = 0; number < TESTROWS_KIT_FILES; number++) {
        testrows_kit_file file = testrows_kit_file_at(number);
        core_buf_t into;
        CHECK(test, core_buf_init(&into, kept_rows, sizeof kept_rows));
        testrows_kit_put(&into, file.form, file.text, TESTROWS_KIT_WHOLE);
        for (size_t turn = 0; turn < sizeof sizes / sizeof sizes[0]; turn++) {
            CHECK_EQ_STR(test, testrows_kit_rows(file.form, file.text, sizes[turn]), core_buf_cstr(&into));
        }
    }
}

typedef struct first_error {
    size_t number;
    const char *file;
    uint32_t line;
    uint32_t column;
    const char *text;
    size_t rows;
} first_error;

static void t_the_first_error_of_a_compiler_run_is_found(ctest_t *test) {
    static const first_error rows[] = {
        {FILE_PLAIN, "lib/ds/kettle/tests/kettle_test.c", 193, 58, "use of undeclared identifier 'kettle_lid'", 2},
        {FILE_MACRO, "lib/io/stove/flame.h", 7, 3, "expected identifier", 1},
        {FILE_HEADER, "lib/sim/cup/cup.h", 64, 10, "'lib/base/spoon/spoon.h' file not found", 1},
    };
    static testrows_scan scan;
    for (size_t turn = 0; turn < sizeof rows / sizeof rows[0]; turn++) {
        core_str_t rest = testrows_kit_file_at(rows[turn].number).text;
        size_t count = 1;
        testrows_row row;
        CHECK(test, testrows_begin(&scan, TESTROWS_COMPILER, testrows_kit_given()));
        CHECK(test, testrows_feed(&scan, &rest, &row));
        CHECK_EQ_U64(test, row.what, TESTROWS_IS_ERROR);
        CHECK(test, core_str_eq(row.file, core_str_from_cstr(rows[turn].file)));
        CHECK_EQ_U64(test, row.line, rows[turn].line);
        CHECK_EQ_U64(test, row.column, rows[turn].column);
        CHECK(test, core_str_eq(row.text, core_str_from_cstr(rows[turn].text)));
        while (testrows_feed(&scan, &rest, &row) || testrows_finish(&scan, &row)) {
            count++;
        }
        CHECK_EQ_U64(test, count, rows[turn].rows);
    }
}

static void t_one_error_stops_two_targets(ctest_t *test) {
    static const testrows_status wanted[] = {TESTROWS_PASS, TESTROWS_FAIL, TESTROWS_NOT_RUN, TESTROWS_FAIL, TESTROWS_FAIL};
    static testrows_scan scan;
    core_str_t rest = testrows_kit_file_at(FILE_RED).text;
    testrows_row row;
    size_t errors = 0;
    CHECK(test, testrows_begin(&scan, TESTROWS_REPORT, testrows_kit_given()));
    for (size_t turn = 0; turn < sizeof wanted / sizeof wanted[0]; turn++) {
        CHECK(test, testrows_feed(&scan, &rest, &row));
        CHECK_EQ_U64(test, row.what, TESTROWS_IS_TARGET);
        CHECK_EQ_U64(test, row.status, wanted[turn]);
    }
    CHECK(test, !testrows_feed(&scan, &rest, &row));
    while (testrows_finish(&scan, &row)) {
        CHECK_EQ_U64(test, row.what, TESTROWS_IS_ERROR);
        errors++;
    }
    CHECK_EQ_U64(test, errors, 3);
}

CTEST_SUITE("testrows_files", {"every_file_gives_its_rows", t_every_file_gives_its_rows},
            {"pieces_change_nothing", t_pieces_change_nothing},
            {"the_first_error_of_a_compiler_run_is_found", t_the_first_error_of_a_compiler_run_is_found},
            {"one_error_stops_two_targets", t_one_error_stops_two_targets})
