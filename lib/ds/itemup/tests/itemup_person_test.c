#include <stdint.h>

#include "ctest/ctest.h"
#include "lib/ds/itemup/itemup.h"
#include "lib/ds/itemup/tests/itemup_kit.h"

static itemup_trouble raised(uint32_t seq) {
    itemup_trouble trouble = itemup_kit_trouble(seq);
    itemup_kit_twelve();
    return itemup_kit_raise(&trouble)->trouble;
}

static void comes_back(ctest_t *test, itemup_agreed_kind kind) {
    itemup_trouble trouble = raised(2);
    const itemup_answer *answer;
    uint32_t changed;
    itemup_kit_rests(itemup_kit_agree(kind, ITEMUP_KIT_PERSON, false), 4);
    changed = itemup_kit_agree(kind, ITEMUP_KIT_PERSON, true);
    itemup_kit_rests(changed, 3);
    itemup_kit_rests(changed, 9);
    itemup_kit_other_event(2);
    answer = itemup_kit_redesign(&trouble);
    CHECK_EQ_U64(test, answer->word, ITEMUP_SETTLED);
    CHECK_EQ_U64(test, answer->question_count, 1);
    CHECK_EQ_U64(test, answer->questions[0], changed);
    CHECK(test, itemup_kit_acts(".CC.GGG.C..."));
    CHECK(test, itemup_kit_waits("..W.....W..."));
}

static void t_r8_a_changed_example_comes_back_to_the_person(ctest_t *test) {
    comes_back(test, ITEMUP_EXAMPLE);
}

static void t_r8_a_changed_rule_comes_back_to_the_person(ctest_t *test) {
    comes_back(test, ITEMUP_RULE);
}

static void t_r8_a_changed_mockup_comes_back_to_the_person(ctest_t *test) {
    comes_back(test, ITEMUP_MOCKUP);
}

static void t_r8_also_when_an_upper_level_made_the_change(ctest_t *test) {
    itemup_trouble trouble = raised(5);
    const itemup_answer *answer;
    uint32_t changed;
    trouble = itemup_kit_redesign(&trouble)->trouble;
    CHECK(test, itemup_kit_is(&trouble.level, 1));
    changed = itemup_kit_agree(ITEMUP_EXAMPLE, ITEMUP_KIT_PERSON, true);
    itemup_kit_rests(changed, 5);
    itemup_kit_rests(changed, 1);
    answer = itemup_kit_redesign(&trouble);
    CHECK_EQ_U64(test, answer->word, ITEMUP_SETTLED);
    CHECK_EQ_U64(test, answer->question_count, 1);
    CHECK(test, itemup_kit_acts("GG..C......."));
    CHECK(test, itemup_kit_waits("W...W......."));
}

static void t_what_nobody_agreed_to_is_checked_without_a_question(ctest_t *test) {
    itemup_trouble trouble = raised(2);
    uint32_t changed = itemup_kit_agree(ITEMUP_EXAMPLE, 0, true);
    itemup_kit_rests(changed, 2);
    itemup_kit_rests(changed, 4);
    CHECK_EQ_U64(test, itemup_kit_redesign(&trouble)->word, ITEMUP_SETTLED);
    CHECK_EQ_U64(test, itemup_kit_redesign(&trouble)->question_count, 0);
    CHECK(test, itemup_kit_acts(".C.CGGG....."));
    CHECK(test, itemup_kit_waits("............"));
}

static void t_a_finished_part_is_repaired_after_the_person(ctest_t *test) {
    itemup_trouble trouble = raised(5);
    itemup_kit_close(6, ITEMBOOK_DONE);
    itemup_kit_rests(itemup_kit_agree(ITEMUP_RULE, ITEMUP_KIT_PERSON, true), 6);
    itemup_kit_other_event(5);
    (void)itemup_kit_redesign(&trouble);
    CHECK(test, itemup_kit_acts("....CR......"));
    CHECK(test, itemup_kit_waits(".....W......"));
}

static void t_a_change_is_a_question_although_nothing_rests_on_it(ctest_t *test) {
    itemup_trouble trouble = raised(5);
    (void)itemup_kit_agree(ITEMUP_RULE, ITEMUP_KIT_PERSON, true);
    (void)itemup_kit_agree(ITEMUP_RULE, ITEMUP_KIT_PERSON, true);
    itemup_kit_other_event(5);
    CHECK_EQ_U64(test, itemup_kit_redesign(&trouble)->question_count, 2);
    CHECK_EQ_U64(test, itemup_kit_redesign(&trouble)->questions[1], 1);
    CHECK(test, itemup_kit_waits("............"));
}

CTEST_SUITE("itemup_person", {"r8_a_changed_example_comes_back_to_the_person", t_r8_a_changed_example_comes_back_to_the_person},
            {"r8_a_changed_rule_comes_back_to_the_person", t_r8_a_changed_rule_comes_back_to_the_person},
            {"r8_a_changed_mockup_comes_back_to_the_person", t_r8_a_changed_mockup_comes_back_to_the_person},
            {"r8_also_when_an_upper_level_made_the_change", t_r8_also_when_an_upper_level_made_the_change},
            {"what_nobody_agreed_to_is_checked_without_a_question", t_what_nobody_agreed_to_is_checked_without_a_question},
            {"a_finished_part_is_repaired_after_the_person", t_a_finished_part_is_repaired_after_the_person},
            {"a_change_is_a_question_although_nothing_rests_on_it", t_a_change_is_a_question_although_nothing_rests_on_it})
