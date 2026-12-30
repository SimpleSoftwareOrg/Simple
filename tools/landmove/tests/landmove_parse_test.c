#include <string.h>

#include "ctest/ctest.h"
#include "tools/landmove/tests/landmove_kit.h"

typedef struct version_row {
    const char *text;
    uint32_t version;
} version_row;

static const char ones[] = "1111111111111111111111111111111111111111";

static void versions_are_read_as_numbers(ctest_t *test) {
    static const version_row rows[] = {
        {"git version 2.45.0\n", 2045}, {"git version 2.9.5\n", 2009}, {"git version 2.100.1\n", 2100}, {"git version 3.0.rc1\n", 3000},
        {"git version 2.45.1.windows.1\n", 2045}, {"git version 2\n", 0}, {"git version 2.x\n", 0}, {"git version 2.1000\n", 0},
        {"version 2.45\n", 0}, {" git version 2.45\n", 0}, {"", 0}, {"git version ", 0},
    };
    for (size_t row = 0; row < sizeof rows / sizeof rows[0]; row++) {
        uint32_t version = 1;
        CHECK(test, landmove_parse_version(core_str_from_cstr(rows[row].text), &version) == (rows[row].version != 0));
        CHECK_EQ_U64(test, version, rows[row].version);
    }
}

static uint64_t sides(const landmove_row *row) {
    return (row->before_there ? 1u : 0u) + (row->after_there ? 2u : 0u) + (row->after_plain ? 4u : 0u) + (row->before_plain ? 8u : 0u);
}

static void rows_of_a_difference_are_read(ctest_t *test) {
    static const char text[] =
        ":000000 100755 0000000000000000000000000000000000000000 1111111111111111111111111111111111111111 A\0lib/new one.c\0"
        ":100644 160000 1111111111111111111111111111111111111111 0000000000000000000000000000000000000000 M\0lib/two\0";
    core_str_t rest = {text, sizeof text - 1};
    landmove_row row;
    CHECK(test, landmove_parse_row(&rest, &row));
    CHECK(test, core_str_eq(row.path, core_str_from_cstr("lib/new one.c")));
    CHECK_EQ_U64(test, sides(&row), 6);
    CHECK(test, strcmp(row.after.hex, ones) == 0);
    CHECK(test, landmove_parse_row(&rest, &row));
    CHECK(test, core_str_eq(row.path, core_str_from_cstr("lib/two")));
    CHECK_EQ_U64(test, sides(&row), 11);
    CHECK(test, !landmove_parse_row(&rest, &row));
}

static void a_row_that_is_cut_is_refused(ctest_t *test) {
    static const char text[] = ":100644 100644 0000000000000000000000000000000000000000 1111111111111111111111111111111111111111 M\0lib/one.c\0";
    landmove_row row;
    for (size_t length = 0; length < sizeof text - 1; length++) {
        core_str_t rest = {text, length};
        CHECK(test, !landmove_parse_row(&rest, &row));
    }
    core_str_t empty_path = {":100644 100644 0000000000000000000000000000000000000000 1111111111111111111111111111111111111111 M\0\0x\0", 102};
    CHECK(test, !landmove_parse_row(&empty_path, &row));
}

static void the_newest_landing_is_the_highest_number(ctest_t *test) {
    static const char text[] = "Title\n\nLanding: 7 1/1\nLanding-change: 1.1\nLanding-question: sha256:1111111111111111111111111111111111111111"
        "111111111111111111111111\n"
        "\0Prose\nLanding: 90 of them\n\0Title\n\nLanding: 9 1/1\nLanding-change: 1.1\nLanding-question: sha256:1111111111111111111111111111111111111111"
        "111111111111111111111111\n\0Last words\n";
    static landmark_mark mark;
    uint32_t landing = 1;
    CHECK(test, landmove_parse_newest((core_str_t){text, sizeof text - 1}, &mark, &landing));
    CHECK_EQ_U64(test, landing, 9);
    CHECK(test, landmove_parse_newest((core_str_t){"", 0}, &mark, &landing));
    CHECK_EQ_U64(test, landing, 0);
}

static void a_full_page_without_a_landing_is_not_known(ctest_t *test) {
    static char text[LANDMOVE_LANDINGS_READ * 2];
    static landmark_mark mark;
    uint32_t landing = 1;
    for (size_t place = 0; place < sizeof text; place += 2) text[place] = 'x';
    CHECK(test, !landmove_parse_newest((core_str_t){text, sizeof text}, &mark, &landing));
    CHECK(test, landmove_parse_newest((core_str_t){text, sizeof text - 2}, &mark, &landing));
}

CTEST_SUITE("landmove_parse", {"versions_are_read_as_numbers", versions_are_read_as_numbers},
            {"rows_of_a_difference_are_read", rows_of_a_difference_are_read}, {"a_row_that_is_cut_is_refused", a_row_that_is_cut_is_refused},
            {"the_newest_landing_is_the_highest_number", the_newest_landing_is_the_highest_number},
            {"a_full_page_without_a_landing_is_not_known", a_full_page_without_a_landing_is_not_known})
