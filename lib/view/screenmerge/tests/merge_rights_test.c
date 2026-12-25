#include <stddef.h>
#include <stdio.h>
#include <string.h>

#include "ctest/ctest.h"
#include "lib/view/screenmerge/tests/merge_kit.h"

static const char MERGE_FOURTEEN[] = "order b00 b01 b02 b03 b04 b05 b06 b07 b08 b09 b10 b11 b12 b13";

static bool merge_rights_said(const char *name) {
    return strstr(merge_kit_names(), name) != NULL || strstr(merge_kit_left_out(), name) != NULL;
}

static void t_each_block_taken_away_is_in_no_page_note_or_count(ctest_t *test) {
    char name[8];
    for (uint16_t block = 0; block < 14; block++) {
        CHECK(test, merge_kit_lay(&(merge_kit_try){.compiled = MERGE_FOURTEEN, .without = (uint16_t)(block + 1), .reads = 1}));
        CHECK(test, snprintf(name, sizeof name, "b%02u", (unsigned)block) == 3);
        CHECK(test, !merge_rights_said(name));
        CHECK_EQ_U64(test, merge_kit_page()->count, 12);
        CHECK_EQ_U64(test, merge_kit_page()->reads, 12);
        CHECK_EQ_U64(test, merge_kit_page()->left_out_count, 1);
    }
}

static void t_an_entry_taken_away_is_not_in_the_menu(ctest_t *test) {
    CHECK(test, merge_kit_menu(&(merge_kit_try){.compiled = "order b00 b01 b02", .without = 2, .most = 40}));
    CHECK_EQ_STR(test, merge_kit_menu_names(), "b00 b02");
}

static void t_a_page_without_the_right_is_no_page(ctest_t *test) {
    CHECK(test, !merge_kit_lay(&(merge_kit_try){.compiled = "order b00", .without = MERGE_KIT_PAGE_AREA}));
    CHECK_EQ_U64(test, merge_kit_page()->count, 0);
    CHECK_EQ_U64(test, merge_kit_page()->title.len, 0);
    CHECK(test, !merge_kit_menu(&(merge_kit_try){.compiled = "order b00", .without = MERGE_KIT_PAGE_AREA}));
    CHECK_EQ_STR(test, merge_kit_menu_names(), "");
}

static void t_without_anybody_to_ask_nothing_is_shown(ctest_t *test) {
    CHECK(test, !merge_kit_lay(&(merge_kit_try){.compiled = "order b00", .nobody = true}));
    CHECK_EQ_U64(test, merge_kit_page()->count, 0);
}

CTEST_SUITE("screenmerge_rights",
    { "each_block_taken_away_is_in_no_page_note_or_count", t_each_block_taken_away_is_in_no_page_note_or_count },
    { "an_entry_taken_away_is_not_in_the_menu", t_an_entry_taken_away_is_not_in_the_menu },
    { "a_page_without_the_right_is_no_page", t_a_page_without_the_right_is_no_page },
    { "without_anybody_to_ask_nothing_is_shown", t_without_anybody_to_ask_nothing_is_shown })
