#include <string.h>

#include "ctest/ctest.h"
#include "lib/mod/switches/catalog/switches_book.h"

static const char name_48[] = "a_name_with_as_many_bytes_as_a_name_may_have_abc";
static const char name_49[] = "a_name_with_as_many_bytes_as_a_name_may_have_abcd";
static char about_160[SWITCHES_ABOUT_MOST + 1];
static char about_161[SWITCHES_ABOUT_MOST + 2];

static bool good(const char *name, const char *about) {
    const switches_code codes[] = {{"first", "The first one.", false}, {name, about, true}};
    const switches_table table = {.codes = codes, .count = 2};
    return switches_table_good(&table);
}

static void t_a_table_is_good_up_to_its_limits(ctest_t *test) {
    memset(about_160, 'x', SWITCHES_ABOUT_MOST);
    memset(about_161, 'x', SWITCHES_ABOUT_MOST + 1);
    CHECK(test, good("second", "The second one."));
    CHECK_EQ_U64(test, strlen(name_48), SWITCHES_NAME_MOST);
    CHECK(test, good(name_48, about_160));
    CHECK(test, !good(name_49, about_160));
    CHECK(test, !good(name_48, about_161));
    CHECK(test, !good("", "No name."));
    CHECK(test, !good(NULL, "No name."));
    CHECK(test, !good("second", ""));
    CHECK(test, !good("second", NULL));
    CHECK(test, !good("first", "The same name twice."));
}

static void t_a_table_without_rows_is_good_only_when_it_says_so(ctest_t *test) {
    const switches_table none = {.codes = NULL, .count = 0};
    const switches_table lost = {.codes = NULL, .count = 1};
    CHECK(test, switches_table_good(&none));
    CHECK(test, !switches_table_good(&lost));
}

static void t_a_row_holds_the_longest_texts(ctest_t *test) {
    const switches_code code = {name_48, about_160, false};
    switches_row row;
    memset(about_160, 'x', SWITCHES_ABOUT_MOST);
    row = switches_row_of(&code);
    CHECK_EQ_U64(test, row.name_bytes, SWITCHES_NAME_MOST);
    CHECK_EQ_U64(test, row.about_bytes, SWITCHES_ABOUT_MOST);
    CHECK_EQ_U64(test, row.starts, SWITCHES_STARTS_OFF);
    CHECK(test, memcmp(row.name, name_48, SWITCHES_NAME_MOST) == 0 && memcmp(row.about, about_160, SWITCHES_ABOUT_MOST) == 0);
}

CTEST_SUITE("switches_table",
            {"a_table_is_good_up_to_its_limits", t_a_table_is_good_up_to_its_limits},
            {"a_table_without_rows_is_good_only_when_it_says_so", t_a_table_without_rows_is_good_only_when_it_says_so},
            {"a_row_holds_the_longest_texts", t_a_row_holds_the_longest_texts})
