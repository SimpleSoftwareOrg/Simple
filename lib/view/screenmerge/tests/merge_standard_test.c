#include <stddef.h>

#include "ctest/ctest.h"
#include "lib/view/screenmerge/tests/merge_kit.h"

static const char MERGE_MENU[] = "order b00 b01 b02 b03 b04 b05 b06 b07 b08 b09 b10 b11 b12 b13 b14 b15 b16 b17 b18 b19 "
                                 "b20 b21 b22 b23 b24 b25 b26 b27 b28 b29 b30 b31 b32 b33 b34 b35 b36 b37 b38 b39";

static void t_the_compiled_standard_is_the_page(ctest_t *test) {
    CHECK(test, merge_kit_lay(&(merge_kit_try){.compiled = "order b02 b00 b01\nset b00 rows 8\nsize b01 half", .reads = 1}));
    const screenmerge_page *page = merge_kit_page();
    CHECK_EQ_STR(test, merge_kit_names(), "b02 b00 b01");
    CHECK(test, core_str_eq(page->title, core_str_from_cstr("Tonight")));
    CHECK_EQ_U64(test, page->reads, 3);
    CHECK_EQ_U64(test, page->left_out_count, 0);
    CHECK_EQ_U64(test, page->club_unreadable, 0);
    CHECK_EQ_U64(test, page->blocks[1].value_count, 2);
    CHECK_EQ_STR(test, merge_kit_value(1, 0), "8");
    CHECK_EQ_STR(test, merge_kit_value(0, 0), "5");
    CHECK_EQ_STR(test, merge_kit_value(0, 1), "always");
    CHECK_EQ_U64(test, page->blocks[2].width, SCREENSHEET_HALF);
    CHECK_EQ_U64(test, page->blocks[0].width, SCREENSHEET_FULL);
}

static void t_the_sheet_of_the_club_stands_over_the_compiled_one(ctest_t *test) {
    static const char club[] = "title Our night\norder b01 b00_2 b00\nclosed b02\nadded b00_2\nset b00 rows 9\nset b00_2 show line\nsize b01 third";
    CHECK(test, merge_kit_lay(&(merge_kit_try){.compiled = "order b00 b01 b02\nset b00 rows 8\nset b00 show line\nsize b01 half", .club = club}));
    CHECK_EQ_STR(test, merge_kit_names(), "b01 b00_2 b00");
    CHECK(test, core_str_eq(merge_kit_page()->title, core_str_from_cstr("Our night")));
    CHECK_EQ_U64(test, merge_kit_page()->blocks[0].width, SCREENSHEET_THIRD);
    CHECK_EQ_U64(test, merge_kit_page()->blocks[1].copy, 2);
    CHECK_EQ_STR(test, merge_kit_value(1, 0), "5");
    CHECK_EQ_STR(test, merge_kit_value(1, 1), "line");
    CHECK_EQ_STR(test, merge_kit_value(2, 0), "9");
    CHECK_EQ_STR(test, merge_kit_value(2, 1), "line");
}

static void t_a_value_no_longer_allowed_gives_the_one_below(ctest_t *test) {
    CHECK(test, merge_kit_lay(&(merge_kit_try){.compiled = "order b00 b01\nset b00 rows 8\nset b01 rows 50", .club = "set b00 rows 41"}));
    CHECK_EQ_STR(test, merge_kit_value(0, 0), "8");
    CHECK_EQ_STR(test, merge_kit_value(1, 0), "5");
}

static void t_an_unreadable_sheet_of_the_club_gives_the_compiled_page(ctest_t *test) {
    CHECK(test, merge_kit_lay(&(merge_kit_try){.compiled = "order b00 b01", .club = "closed b00\norder b01"}));
    CHECK_EQ_STR(test, merge_kit_names(), "b00 b01");
    CHECK_EQ_U64(test, merge_kit_page()->club_unreadable, 1);
}

static void t_a_line_of_a_newer_version_does_not_stop_a_look(ctest_t *test) {
    CHECK(test, merge_kit_lay(&(merge_kit_try){.compiled = "order b00 b01", .club = "closed b00\nglow b01"}));
    CHECK_EQ_STR(test, merge_kit_names(), "b01");
    CHECK_EQ_U64(test, merge_kit_page()->club_unreadable, 0);
}

static void t_the_13th_block_and_the_13th_read_are_left_out_and_named(ctest_t *test) {
    merge_kit_try how = {.compiled = "order b00 b01 b02 b03 b04 b05 b06 b07 b08 b09 b10 b11"};
    CHECK(test, merge_kit_lay(&how));
    CHECK_EQ_U64(test, merge_kit_page()->count, 12);
    CHECK_EQ_STR(test, merge_kit_left_out(), "");
    how.compiled = "order b00 b01 b02 b03 b04 b05 b06 b07 b08 b09 b10 b11 b12";
    CHECK(test, merge_kit_lay(&how));
    CHECK_EQ_U64(test, merge_kit_page()->count, 12);
    CHECK_EQ_STR(test, merge_kit_left_out(), "b12");
    how.most = 40;
    CHECK(test, merge_kit_lay(&how));
    CHECK_EQ_U64(test, merge_kit_page()->count, 12);
    CHECK(test, merge_kit_lay(&(merge_kit_try){.compiled = "order b00 b01 b02 b03", .reads = 3}));
    CHECK_EQ_U64(test, merge_kit_page()->reads, 12);
    CHECK_EQ_STR(test, merge_kit_left_out(), "");
    CHECK(test, merge_kit_lay(&(merge_kit_try){.compiled = "order b00 b01 b02 b03 b04", .reads = 3}));
    CHECK_EQ_U64(test, merge_kit_page()->reads, 12);
    CHECK_EQ_STR(test, merge_kit_left_out(), "b04");
    CHECK(test, merge_kit_lay(&(merge_kit_try){.compiled = "order b00 b01 b02", .most = 2}));
    CHECK_EQ_STR(test, merge_kit_left_out(), "b02");
}

static void t_a_menu_gives_40_names_in_order(ctest_t *test) {
    CHECK(test, merge_kit_menu(&(merge_kit_try){.compiled = MERGE_MENU, .most = 40, .reads = 3}));
    CHECK_EQ_STR(test, merge_kit_menu_names(), MERGE_MENU + 6);
    CHECK(test, merge_kit_menu(&(merge_kit_try){.compiled = "order b00 b01 b02", .club = "order b02 b01 b00", .most = 40}));
    CHECK_EQ_STR(test, merge_kit_menu_names(), "b02 b01 b00");
}

CTEST_SUITE("screenmerge_standard",
    { "the_compiled_standard_is_the_page", t_the_compiled_standard_is_the_page },
    { "the_sheet_of_the_club_stands_over_the_compiled_one", t_the_sheet_of_the_club_stands_over_the_compiled_one },
    { "a_value_no_longer_allowed_gives_the_one_below", t_a_value_no_longer_allowed_gives_the_one_below },
    { "an_unreadable_sheet_of_the_club_gives_the_compiled_page", t_an_unreadable_sheet_of_the_club_gives_the_compiled_page },
    { "a_line_of_a_newer_version_does_not_stop_a_look", t_a_line_of_a_newer_version_does_not_stop_a_look },
    { "the_13th_block_and_the_13th_read_are_left_out_and_named", t_the_13th_block_and_the_13th_read_are_left_out_and_named },
    { "a_menu_gives_40_names_in_order", t_a_menu_gives_40_names_in_order })
