#include <stdint.h>
#include <string.h>

#include "ctest/ctest.h"
#include "lib/ds/itemup/itemup.h"
#include "lib/ds/itemup/tests/itemup_kit.h"

static itemup_trouble raised(uint32_t seq) {
    itemup_trouble trouble = itemup_kit_trouble(seq);
    itemup_kit_twelve();
    return itemup_kit_raise(&trouble)->trouble;
}

static void t_a_brother_whose_event_changed_is_checked_again_the_others_not(ctest_t *test) {
    itemup_trouble trouble = raised(2);
    const itemup_answer *answer;
    itemup_kit_other_event(2);
    itemup_kit_other_event(3);
    answer = itemup_kit_redesign(&trouble);
    CHECK_EQ_U64(test, answer->word, ITEMUP_SETTLED);
    CHECK_EQ_U64(test, answer->trouble.ups, 1);
    CHECK(test, itemup_kit_is(&answer->trouble.level, 2));
    CHECK(test, itemup_kit_acts(".CC.GGG....."));
    CHECK(test, itemup_kit_waits("............"));
}

static void t_both_ends_of_a_new_event_are_checked(ctest_t *test) {
    itemup_trouble trouble = raised(2);
    itemup_kit_new_link(2, 4);
    (void)itemup_kit_redesign(&trouble);
    CHECK(test, itemup_kit_acts(".C.CGGG....."));
}

static void t_a_finished_brother_gets_a_repair_and_is_not_opened_again(ctest_t *test) {
    itemup_trouble trouble = raised(5);
    const itembook_how finished[] = {ITEMBOOK_DONE, ITEMBOOK_APPROVED, ITEMBOOK_ALREADY_DONE};
    for (uint32_t index = 0; index < sizeof finished / sizeof finished[0]; index++) {
        itemup_kit_twelve();
        itemup_kit_close(6, finished[index]);
        itemup_kit_close(7, ITEMBOOK_DONE);
        itemup_kit_new_link(5, 6);
        CHECK_EQ_U64(test, itemup_kit_redesign(&trouble)->word, ITEMUP_SETTLED);
        CHECK(test, itemup_kit_acts("....CR......"));
    }
}

static void t_a_dropped_brother_gets_nothing(ctest_t *test) {
    itemup_trouble trouble = raised(5);
    const itembook_how dropped[] = {ITEMBOOK_DROPPED, ITEMBOOK_DOUBLE, ITEMBOOK_REPLACED};
    for (uint32_t index = 0; index < sizeof dropped / sizeof dropped[0]; index++) {
        itemup_kit_twelve();
        itemup_kit_close(6, dropped[index]);
        itemup_kit_new_link(5, 6);
        (void)itemup_kit_redesign(&trouble);
        CHECK(test, itemup_kit_acts("....C......."));
    }
}

static void t_one_part_gets_one_repair(ctest_t *test) {
    itemup_trouble trouble = raised(5);
    itemup_kit_close(6, ITEMBOOK_DONE);
    itemup_kit_open_for(13, 2, 6);
    itemup_kit_new_link(5, 6);
    (void)itemup_kit_redesign(&trouble);
    CHECK(test, itemup_kit_acts("....C.......C"));
    itemup_kit_close(13, ITEMBOOK_DONE);
    (void)itemup_kit_redesign(&trouble);
    CHECK(test, itemup_kit_acts("....C.......R"));
}

static void t_an_item_of_the_same_part_that_stays_does_not_take_the_repair(ctest_t *test) {
    itemup_trouble trouble = raised(2);
    itemup_kit_open_for(13, 4, 9);
    itemup_kit_close(9, ITEMBOOK_DONE);
    itemup_kit_leaves(3);
    itemup_kit_other_event(2);
    (void)itemup_kit_redesign(&trouble);
    CHECK(test, itemup_kit_acts(".CX.GGGXRX..."));
}

static void t_a_gone_item_of_the_same_part_does_not_take_the_repair(ctest_t *test) {
    itemup_trouble trouble = raised(2);
    itemup_kit_close(6, ITEMBOOK_DONE);
    itemup_kit_open_for(13, 4, 6);
    itemup_kit_leaves(6);
    itemup_kit_other_event(2);
    (void)itemup_kit_redesign(&trouble);
    CHECK(test, itemup_kit_acts(".C..GRG.....X"));
}

static void t_an_item_that_is_gone_with_the_one_above_does_not_take_the_repair(ctest_t *test) {
    itemup_trouble trouble = raised(2);
    itemup_kit_close(6, ITEMBOOK_DONE);
    itemup_kit_open_for(13, 4, 6);
    itemup_kit_leaves(4);
    itemup_kit_other_event(2);
    itemup_kit_other_event(6);
    (void)itemup_kit_redesign(&trouble);
    CHECK(test, itemup_kit_acts(".C.XGRG...XXX"));
}

static void t_without_a_change_it_goes_one_more_level_up_with_the_same_proof(ctest_t *test) {
    itemup_trouble trouble = raised(5);
    const itemup_answer *answer;
    itemup_kit_other_event(6);
    (void)itemup_kit_agree(ITEMUP_EXAMPLE, ITEMUP_KIT_PERSON, true);
    answer = itemup_kit_redesign(&trouble);
    CHECK_EQ_U64(test, answer->word, ITEMUP_GOES_UP);
    CHECK(test, itemup_kit_is(&answer->trouble.item, 5) && itemup_kit_is(&answer->trouble.level, 1));
    CHECK_EQ_U64(test, answer->trouble.ups, 2);
    CHECK(test, memcmp(&answer->trouble.proof, &trouble.proof, sizeof trouble.proof) == 0);
    CHECK_EQ_U64(test, answer->question_count, 0);
    CHECK(test, itemup_kit_acts("DP..P......."));
    trouble = answer->trouble;
    itemup_kit_twelve();
    answer = itemup_kit_redesign(&trouble);
    CHECK_EQ_U64(test, answer->word, ITEMUP_ASKS);
    CHECK(test, itemup_kit_is(&answer->trouble.level, 1));
    CHECK(test, itemup_kit_acts("PP..P......."));
}

static void t_after_two_levels_all_that_stood_still_goes_on(ctest_t *test) {
    itemup_trouble trouble = raised(5);
    trouble = itemup_kit_redesign(&trouble)->trouble;
    itemup_kit_other_event(5);
    itemup_kit_other_event(12);
    CHECK_EQ_U64(test, itemup_kit_redesign(&trouble)->word, ITEMUP_SETTLED);
    CHECK(test, itemup_kit_acts(".G..C......C"));
}

static void t_a_change_for_the_level_between_lets_that_level_think_again(ctest_t *test) {
    itemup_trouble trouble = raised(5);
    const itemup_answer *answer;
    trouble = itemup_kit_redesign(&trouble)->trouble;
    itemup_kit_new_link(2, 3);
    answer = itemup_kit_redesign(&trouble);
    CHECK_EQ_U64(test, answer->word, ITEMUP_COMES_DOWN);
    CHECK(test, itemup_kit_is(&answer->trouble.level, 2));
    CHECK_EQ_U64(test, answer->trouble.ups, 2);
    CHECK(test, itemup_kit_acts(".DC.P......."));
}

static void t_the_fourth_time_asks_also_after_a_new_design(ctest_t *test) {
    itemup_trouble trouble = raised(5);
    trouble.ups = ITEMUP_TIMES_MOST;
    CHECK_EQ_U64(test, itemup_kit_redesign(&trouble)->word, ITEMUP_ASKS);
    CHECK_EQ_U64(test, itemup_kit_redesign(&trouble)->trouble.ups, ITEMUP_TIMES_MOST);
    CHECK(test, itemup_kit_is(&itemup_kit_redesign(&trouble)->trouble.level, 2));
    CHECK(test, itemup_kit_acts(".P..P......."));
}

static void t_a_change_that_is_no_event_helps_too(ctest_t *test) {
    itemup_trouble trouble = raised(2);
    itemup_kit_given()->other_change = true;
    CHECK_EQ_U64(test, itemup_kit_redesign(&trouble)->word, ITEMUP_SETTLED);
    CHECK(test, itemup_kit_acts(".C..GGG....."));
}

static void t_a_change_below_the_item_helps_too(ctest_t *test) {
    itemup_trouble trouble = raised(2);
    itemup_kit_other_event(6);
    CHECK_EQ_U64(test, itemup_kit_redesign(&trouble)->word, ITEMUP_SETTLED);
    CHECK(test, itemup_kit_acts(".C..GCG....."));
}

static void t_a_part_that_left_the_design_is_gone_with_all_below_it(ctest_t *test) {
    itemup_trouble trouble = raised(2);
    itemup_kit_leaves(2);
    itemup_kit_leaves(3);
    itemup_kit_close(9, ITEMBOOK_DONE);
    CHECK_EQ_U64(test, itemup_kit_redesign(&trouble)->word, ITEMUP_SETTLED);
    CHECK(test, itemup_kit_acts(".XX.XXXXRX.."));
}

static void t_an_item_that_is_no_part_of_the_design_is_left_alone(ctest_t *test) {
    itemup_trouble trouble = raised(2);
    itemup_kit_open_for(13, 1, 77);
    itemup_kit_other_event(2);
    (void)itemup_kit_redesign(&trouble);
    CHECK(test, itemup_kit_acts(".C..GGG......"));
    itemup_kit_other_event(4);
    itemup_kit_given()->place_count = 3;
    (void)itemup_kit_redesign(&trouble);
    CHECK(test, itemup_kit_acts(".C..GGG......"));
}

CTEST_SUITE("itemup_design",
            {"a_brother_whose_event_changed_is_checked_again_the_others_not",
             t_a_brother_whose_event_changed_is_checked_again_the_others_not},
            {"both_ends_of_a_new_event_are_checked", t_both_ends_of_a_new_event_are_checked},
            {"a_finished_brother_gets_a_repair_and_is_not_opened_again", t_a_finished_brother_gets_a_repair_and_is_not_opened_again},
            {"a_dropped_brother_gets_nothing", t_a_dropped_brother_gets_nothing},
            {"one_part_gets_one_repair", t_one_part_gets_one_repair},
            {"an_item_of_the_same_part_that_stays_does_not_take_the_repair",
             t_an_item_of_the_same_part_that_stays_does_not_take_the_repair},
            {"a_gone_item_of_the_same_part_does_not_take_the_repair", t_a_gone_item_of_the_same_part_does_not_take_the_repair},
            {"an_item_that_is_gone_with_the_one_above_does_not_take_the_repair",
             t_an_item_that_is_gone_with_the_one_above_does_not_take_the_repair},
            {"without_a_change_it_goes_one_more_level_up_with_the_same_proof",
             t_without_a_change_it_goes_one_more_level_up_with_the_same_proof},
            {"after_two_levels_all_that_stood_still_goes_on", t_after_two_levels_all_that_stood_still_goes_on},
            {"a_change_for_the_level_between_lets_that_level_think_again",
             t_a_change_for_the_level_between_lets_that_level_think_again},
            {"the_fourth_time_asks_also_after_a_new_design", t_the_fourth_time_asks_also_after_a_new_design},
            {"a_change_that_is_no_event_helps_too", t_a_change_that_is_no_event_helps_too},
            {"a_change_below_the_item_helps_too", t_a_change_below_the_item_helps_too},
            {"a_part_that_left_the_design_is_gone_with_all_below_it", t_a_part_that_left_the_design_is_gone_with_all_below_it},
            {"an_item_that_is_no_part_of_the_design_is_left_alone", t_an_item_that_is_no_part_of_the_design_is_left_alone})
