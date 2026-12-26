#include <string.h>

#include "ctest/ctest.h"
#include "lib/view/pageblocks/tests/pageblocks_kit.h"

static blocks_kit *list_page(uint32_t part, uint32_t loans, uint32_t days, const char *address) {
    blocks_kit *kit = blocks_kit_begin();
    blocks_kit_block(kit, part);
    blocks_kit_give(kit, BLOCKS_SHELVES);
    kit->reads[BLOCKS_LOANS].count = loans;
    kit->reads[BLOCKS_DAYS].count = days;
    kit->reads[BLOCKS_DUTY].count = loans;
    kit->ask.address = core_str_from_cstr(address);
    return kit;
}

static void t_each_list_of_a_block_goes_on_by_itself(ctest_t *test) {
    blocks_kit *kit = list_page(PART_BOTH, 2, 2, "/?after=b1_days.2");
    kit->reads[BLOCKS_LOANS].rest = 3;
    kit->reads[BLOCKS_DAYS].rest = 4;
    kit->reads[BLOCKS_DAYS].before = 2;
    CHECK_EQ_U64(test, blocks_kit_run(kit), PAGEBLOCKS_DONE);
    CHECK_EQ_STR(test, kit->reads[BLOCKS_DAYS].after_text, "2");
    CHECK_EQ_STR(test, kit->reads[BLOCKS_LOANS].after_text, "");
    CHECK(test, blocks_kit_says("\"list\":\"b1\",\"after\":\"2\"") && blocks_kit_says("\"list\":\"b1_days\",\"after\":\"2\""));
    CHECK_EQ_U64(test, blocks_kit_count("You see "), 1);
    kit->ask.address = core_str_from_cstr("/?after=b1.2");
    CHECK_EQ_U64(test, blocks_kit_run(kit), PAGEBLOCKS_DONE);
    CHECK_EQ_STR(test, kit->reads[BLOCKS_DAYS].after_text, "");
    CHECK_EQ_STR(test, kit->reads[BLOCKS_LOANS].after_text, "2");
}

static void t_the_rest_of_a_list_is_counted(ctest_t *test) {
    blocks_kit *kit = list_page(PART_BOTH, 2, 2, "/");
    kit->reads[BLOCKS_LOANS].rest = 17;
    kit->reads[BLOCKS_DAYS].rest = 1;
    CHECK_EQ_U64(test, blocks_kit_run(kit), PAGEBLOCKS_DONE);
    CHECK(test, blocks_kit_says("\"17 more loans.\"") && blocks_kit_says("\"1 more day.\""));
    kit->reads[BLOCKS_LOANS].rest = UINT32_MAX;
    CHECK_EQ_U64(test, blocks_kit_run(kit), PAGEBLOCKS_DONE);
    CHECK(test, blocks_kit_says("\"There are more loans.\""));
}

static void t_a_name_that_is_no_list_starts_at_the_first_row(ctest_t *test) {
    static const char *const addresses[] = {"/?after=b1_loans.2", "/?after=b2.2", "/?after=b1_day.2", "/?after=b1days.2", "/?after=days.2"};
    for (size_t index = 0; index < sizeof addresses / sizeof addresses[0]; index++) {
        blocks_kit *kit = list_page(PART_BOTH, 2, 2, addresses[index]);
        CHECK_EQ_U64(test, blocks_kit_run(kit), PAGEBLOCKS_DONE);
        CHECK(test, blocks_kit_says("Lantern Book") && blocks_kit_says("Winter Hours"));
        CHECK_EQ_STR(test, kit->reads[BLOCKS_LOANS].after_text, "");
        CHECK_EQ_STR(test, kit->reads[BLOCKS_DAYS].after_text, "");
    }
}

static void t_a_joined_list_goes_on_behind_its_last_row(ctest_t *test) {
    blocks_kit *kit = list_page(PART_ALL, 30, 30, "/");
    CHECK_EQ_U64(test, blocks_kit_run(kit), PAGEBLOCKS_DONE);
    CHECK(test, blocks_kit_says("\"id\":\"u10\"") && !blocks_kit_says("\"id\":\"u11\""));
    CHECK(test, blocks_kit_says("\"list\":\"b1\",\"after\":\"u10\""));
    kit->ask.address = core_str_from_cstr("/?after=b1.u10");
    CHECK_EQ_U64(test, blocks_kit_run(kit), PAGEBLOCKS_DONE);
    CHECK(test, !blocks_kit_says("\"id\":\"u10\"") && blocks_kit_says("\"id\":\"u11\"") && blocks_kit_says("\"id\":\"u30\""));
    CHECK(test, blocks_kit_says("You see 41 to 60 of 60.") && !blocks_kit_says("\"after\":\"u"));
    CHECK_EQ_STR(test, kit->reads[BLOCKS_DAYS].after_text, "");
    CHECK_EQ_STR(test, kit->reads[BLOCKS_DUTY].after_text, "");
}

static void t_a_joined_list_whose_row_is_gone_starts_again(ctest_t *test) {
    static const char *const addresses[] = {"/?after=b1.u31", "/?after=b1.u30", "/?after=b1.x"};
    for (size_t index = 0; index < sizeof addresses / sizeof addresses[0]; index++) {
        blocks_kit *kit = list_page(PART_ALL, 30, 30, addresses[index]);
        CHECK_EQ_U64(test, blocks_kit_run(kit), PAGEBLOCKS_DONE);
        CHECK(test, blocks_kit_says("This list has changed, so it starts at the first one again.") && blocks_kit_says("\"id\":\"d1\""));
    }
}

static void t_a_joined_list_ends_where_its_sources_were_cut(ctest_t *test) {
    blocks_kit *kit = list_page(PART_ALL, 5, 5, "/");
    kit->reads[BLOCKS_DAYS].rest = 7;
    CHECK_EQ_U64(test, blocks_kit_run(kit), PAGEBLOCKS_DONE);
    CHECK(test, blocks_kit_says("\"id\":\"u5\"") && blocks_kit_says("Ask Claude for the whole list."));
    CHECK(test, !blocks_kit_says("\"after\":\"u5\""));
    kit->reads[BLOCKS_DUTY].count = 40;
    CHECK_EQ_U64(test, blocks_kit_run(kit), PAGEBLOCKS_DONE);
    CHECK(test, blocks_kit_says("\"after\":\"u35\""));
}

CTEST_SUITE("pageblocks_list", {"each_list_of_a_block_goes_on_by_itself", t_each_list_of_a_block_goes_on_by_itself},
            {"the_rest_of_a_list_is_counted", t_the_rest_of_a_list_is_counted},
            {"a_name_that_is_no_list_starts_at_the_first_row", t_a_name_that_is_no_list_starts_at_the_first_row},
            {"a_joined_list_goes_on_behind_its_last_row", t_a_joined_list_goes_on_behind_its_last_row},
            {"a_joined_list_whose_row_is_gone_starts_again", t_a_joined_list_whose_row_is_gone_starts_again},
            {"a_joined_list_ends_where_its_sources_were_cut", t_a_joined_list_ends_where_its_sources_were_cut})
