#include "ctest/ctest.h"
#include "lib/view/blockpage/tests/blockpage_kit.h"

enum { PAIR_WIDE = 1200, PAIR_WIDER = 1600, PAIR_SCROLL_WEIGHT = BLOCKPAGE_ROOM_PAIR / BLOCKPAGE_ROOM_STEP };

static blockpage_kit *pair_kit(uint32_t blocks, uint32_t beside, uint32_t wide) {
    blockpage_kit *kit = blockpage_kit_begin(blocks);
    for (uint32_t index = 0; index < blocks; index++) kit->blocks[index].beside = (beside >> index & 1) == 1;
    kit->page.wide = wide;
    kit->page.pair = true;
    return kit;
}

static bool pair_weighs(const blockpage_kit *kit, const char *name, int64_t weight) {
    int64_t held = 0;
    return json_get_i64(json_obj_get(blockpage_kit_part(kit, name), core_str_from_cstr("weight")), &held) && held == weight;
}

static void t_a_wide_page_has_two_columns_and_keeps_the_order_of_each(ctest_t *test) {
    blockpage_kit *kit = pair_kit(4, 2 | 8, PAIR_WIDE);
    CHECK(test, blockpage_kit_write(kit));
    CHECK_EQ_STR(test, blockpage_kit_children(kit, "_scroll"), "_head _notes _pair _quiet _who _answers");
    CHECK_EQ_STR(test, blockpage_kit_children(kit, "_pair"), "_pair__main _pair__side");
    CHECK(test, core_str_eq(blockpage_kit_setting(kit, "_pair", "align"), core_str_from_cstr("start")));
    CHECK_EQ_STR(test, blockpage_kit_children(kit, "_pair__main"), "_b1 _b3");
    CHECK_EQ_STR(test, blockpage_kit_children(kit, "_pair__side"), "_b2 _b4");
    CHECK(test, pair_weighs(kit, "_pair__main", 1) && pair_weighs(kit, "_pair__side", 1));
    CHECK(test, pair_weighs(kit, "_scroll", PAIR_SCROLL_WEIGHT) && blockpage_kit_part(kit, "_b2__rule") == NULL);
    CHECK(test, blockpage_kit_part(kit, "_b3__rule") == NULL);
}

static void t_the_two_columns_take_up_to_1040(ctest_t *test) {
    blockpage_kit *kit = pair_kit(2, 2, PAIR_WIDER);
    CHECK(test, blockpage_kit_write(kit));
    CHECK(test, pair_weighs(kit, "_scroll", PAIR_SCROLL_WEIGHT));
    CHECK(test, pair_weighs(kit, "_beside", (PAIR_WIDER - BLOCKPAGE_ROOM_PAIR) / BLOCKPAGE_ROOM_STEP));
}

static void t_one_point_less_is_one_column_with_its_lines(ctest_t *test) {
    blockpage_kit *kit = pair_kit(2, 2, PAIR_WIDE - 1);
    CHECK(test, blockpage_kit_write(kit));
    CHECK_EQ_STR(test, blockpage_kit_children(kit, "_scroll"), "_head _notes _b1 _b2 _quiet _who _answers");
    CHECK(test, blockpage_kit_part(kit, "_pair") == NULL && blockpage_kit_part(kit, "_b2__rule") != NULL);
}

static void t_a_column_with_nothing_in_it_is_no_column(ctest_t *test) {
    for (uint32_t beside = 0; beside <= 3; beside += 3) {
        blockpage_kit *kit = pair_kit(2, beside, PAIR_WIDE);
        CHECK(test, blockpage_kit_write(kit));
        CHECK_EQ_STR(test, blockpage_kit_children(kit, "_scroll"), "_head _notes _b1 _b2 _quiet _who _answers");
        CHECK(test, blockpage_kit_part(kit, "_pair") == NULL);
    }
}

static void t_behind_a_quiet_block_two_columns_say_no_line(ctest_t *test) {
    blockpage_kit *kit = pair_kit(3, 2, PAIR_WIDE);
    kit->blocks[0].quiet = true;
    CHECK(test, blockpage_kit_write(kit));
    CHECK(test, blockpage_kit_at(kit, "b2/_rule") == NULL && blockpage_kit_at(kit, "b3/_rule") == NULL);
    CHECK(test, blockpage_kit_part(kit, "_b2__ruled") == NULL);
}

static const char *pair_stamp(uint32_t count) {
    blockpage_kit *kit = pair_kit(3, 2, PAIR_WIDE);
    kit->blocks[1].quiet = true;
    kit->blocks[1].card = true;
    kit->count = count;
    if (count == 0) kit->rows.state = SCREENFRAME_NONE;
    return blockpage_kit_write(kit) ? blockpage_kit_stamp() : "no page";
}

static void t_the_stamp_of_two_columns_does_not_follow_the_rows(ctest_t *test) {
    const char *stamp = pair_stamp(5);
    CHECK_EQ_STR(test, pair_stamp(0), stamp);
}

CTEST_SUITE("blockpage_pair", {"a_wide_page_has_two_columns_and_keeps_the_order_of_each", t_a_wide_page_has_two_columns_and_keeps_the_order_of_each},
            {"the_two_columns_take_up_to_1040", t_the_two_columns_take_up_to_1040},
            {"one_point_less_is_one_column_with_its_lines", t_one_point_less_is_one_column_with_its_lines},
            {"a_column_with_nothing_in_it_is_no_column", t_a_column_with_nothing_in_it_is_no_column},
            {"behind_a_quiet_block_two_columns_say_no_line", t_behind_a_quiet_block_two_columns_say_no_line},
            {"the_stamp_of_two_columns_does_not_follow_the_rows", t_the_stamp_of_two_columns_does_not_follow_the_rows})
