#include <stdint.h>
#include <string.h>

#include "ctest/ctest.h"
#include "systems/factory_work/run/listing/listing.h"

enum { MANY = 41, LINE = 8, LONG_TITLE = 130, EURO = 3 };

static listing_list list;
static char many[MANY * LINE + 1];
static char longer[LONG_TITLE + 16];

static void read_text(const char *text) {
    listing_read((const unsigned char *)text, strlen(text), &list);
}

static core_str_t held(void) {
    return (core_str_t){.ptr = list.text, .len = list.text_bytes};
}

static void expect_text(ctest_t *test, const char *want) {
    CHECK_EQ_MEM(test, list.text, list.text_bytes, want, strlen(want));
}

static void t_rows_are_kept_and_bad_lines_skipped(ctest_t *test) {
    read_text("576\tREADME says planning\n12a\tno\n\t none\n0\tzero\n123456789\ttoo long\n7\t\n99999999\tlast");
    CHECK_EQ_U64(test, list.count, 2u);
    expect_text(test, "576\tREADME says planning\n99999999\tlast\n");
    read_text("");
    CHECK_EQ_U64(test, list.count, 0u);
    CHECK_EQ_U64(test, list.text_bytes, 0u);
    listing_read(NULL, 9u, &list);
    CHECK_EQ_U64(test, list.count, 0u);
    listing_read((const unsigned char *)"1\tx", 3u, NULL);
}

static void t_control_bytes_become_spaces(ctest_t *test) {
    read_text("5\tone\ttwo\x1b[0m\x7f\n6\tbad \xff byte\n7\tgr\xc3\xbc\xc3\x9f\n");
    CHECK_EQ_U64(test, list.count, 2u);
    expect_text(test, "5\tone two [0m \n7\tgr\xc3\xbc\xc3\x9f\n");
}

static void t_hidden_characters_are_left_out(ctest_t *test) {
    read_text("5\ta\xe2\x80\xae" "b\xc2\xad [x]\n6\t\xe2\x80\x8b\xef\xbb\xbf\n7\tok\n");
    CHECK_EQ_U64(test, list.count, 2u);
    expect_text(test, "5\tab [x]\n7\tok\n");
    read_text("5\tParty \u2764\uFE0F!\n6\t\U0001F468\u200D\U0001F469\u200D\U0001F467\n7\ta\uFE0F\uFE0Fb\n8\t\uFE0F\uFE0F\uFE0F\n");
    CHECK_EQ_U64(test, list.count, 3u);
    expect_text(test, "5\tParty \u2764\uFE0F!\n6\t\U0001F468\u200D\U0001F469\u200D\U0001F467\n7\tab\n");
}

static void t_a_long_title_is_cut_at_a_whole_character(ctest_t *test) {
    memcpy(longer, "8\t", 2u);
    memset(longer + 2, 'a', LONG_TITLE);
    memcpy(longer + 2 + LISTING_TITLE_MAX - 1, "\xe2\x82\xac", EURO);
    longer[2 + LONG_TITLE] = '\0';
    read_text(longer);
    CHECK_EQ_U64(test, list.count, 1u);
    CHECK_EQ_U64(test, list.text_bytes, 2u + LISTING_TITLE_MAX - 1u + 1u);
    CHECK_EQ_I64(test, list.text[list.text_bytes - 2u], 'a');
}

static void t_forty_rows_are_the_most(ctest_t *test) {
    for (uint32_t index = 0; index < MANY; index++) memcpy(many + index * LINE, "42\tname\n", LINE);
    read_text(many);
    CHECK_EQ_U64(test, list.count, LISTING_ROWS_MAX);
    CHECK_EQ_U64(test, list.text_bytes, LISTING_ROWS_MAX * LINE);
}

static void t_the_rows_are_walked_and_found(ctest_t *test) {
    listing_row row;
    size_t place;
    read_text("5\tfive\n60\tsixty\n");
    place = listing_next(held(), 0, &row);
    CHECK_EQ_U64(test, row.number, 5u);
    CHECK_EQ_MEM(test, row.title.ptr, row.title.len, "five", 4u);
    place = listing_next(held(), place, &row);
    CHECK_EQ_U64(test, row.number, 60u);
    CHECK_EQ_U64(test, place, list.text_bytes);
    CHECK_EQ_U64(test, listing_next(held(), place, &row), 0u);
    CHECK_EQ_U64(test, row.number, 0u);
    CHECK_EQ_MEM(test, listing_title(held(), 60u).ptr, listing_title(held(), 60u).len, "sixty", 5u);
    CHECK_EQ_U64(test, listing_title(held(), 6u).len, 0u);
    CHECK_EQ_U64(test, listing_title((core_str_t){NULL, 0}, 6u).len, 0u);
}

CTEST_SUITE("listing",
            {"rows_are_kept_and_bad_lines_skipped", t_rows_are_kept_and_bad_lines_skipped},
            {"control_bytes_become_spaces", t_control_bytes_become_spaces},
            {"hidden_characters_are_left_out", t_hidden_characters_are_left_out},
            {"a_long_title_is_cut_at_a_whole_character", t_a_long_title_is_cut_at_a_whole_character},
            {"forty_rows_are_the_most", t_forty_rows_are_the_most},
            {"the_rows_are_walked_and_found", t_the_rows_are_walked_and_found})
