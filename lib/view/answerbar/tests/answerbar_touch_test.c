#include <string.h>

#include "ctest/ctest.h"
#include "lib/view/answerbar/tests/answerbar_page_kit.h"

static answerbar_kit touch_kit;
static answerbar_page touch_page;

static void touch_wait(ctest_t *test) {
    CHECK(test, answerbar_kit_start(&touch_kit, ANSWERBAR_KIT_RELEASE));
    CHECK_EQ_U64(test, answerbar_kit_choose(&touch_kit, 1, 3000), ANSWERBAR_CHOSEN);
    CHECK_EQ_U64(test, answerbar_kit_give(&touch_kit, 1, 4000), ANSWERBAR_TOUCH);
}

static void touch_not_counted(ctest_t *test) {
    CHECK(test, answerbar_kit_nothing_given(&touch_kit));
    CHECK_EQ_U64(test, touch_kit.bar.phase, ANSWERBAR_ASKING);
    CHECK(test, answerbar_page_kit(&touch_page, &touch_kit));
    CHECK(test, answerbar_page_says(&touch_page, "/answerbar/notice", "Your passkey was not touched in time"));
}

static void t_a_touch_from_before_the_press_does_not_count(ctest_t *test) {
    touch_wait(test);
    CHECK_EQ_U64(test, answerbar_kit_touch(&touch_kit, 3999, 5000), ANSWERBAR_AGAIN);
    touch_not_counted(test);
    CHECK_EQ_U64(test, answerbar_kit_give(&touch_kit, 1, 7000), ANSWERBAR_TOUCH);
    CHECK_EQ_U64(test, answerbar_kit_touch(&touch_kit, 7000, 7000), ANSWERBAR_GIVEN);
}

static void t_a_touch_from_later_than_now_does_not_count(ctest_t *test) {
    touch_wait(test);
    CHECK_EQ_U64(test, answerbar_kit_touch(&touch_kit, 5001, 5000), ANSWERBAR_AGAIN);
    touch_not_counted(test);
}

static void t_a_touch_counts_for_two_minutes(ctest_t *test) {
    touch_wait(test);
    CHECK_EQ_U64(test, answerbar_kit_touch(&touch_kit, 5000, 124000), ANSWERBAR_GIVEN);
    touch_wait(test);
    CHECK_EQ_U64(test, answerbar_kit_touch(&touch_kit, 5000, 124001), ANSWERBAR_AGAIN);
    touch_not_counted(test);
}

static void t_a_touch_that_failed_does_not_count(ctest_t *test) {
    touch_wait(test);
    answerbar_moment moment = answerbar_kit_moment(&touch_kit, 5000);
    answerbar_touch touch = {.number = touch_kit.bar.number, .touched = moment.now};
    CHECK_EQ_U64(test, answerbar_touched(&touch_kit.bar, &touch, &moment, &touch_kit.given), ANSWERBAR_AGAIN);
    touch_not_counted(test);
}

static void t_a_touch_of_another_question_or_person_does_nothing(ctest_t *test) {
    touch_wait(test);
    answerbar_moment moment = answerbar_kit_moment(&touch_kit, 5000);
    answerbar_touch touch = {.number = answerbar_kit_number(900), .touched = moment.now, .good = true};
    CHECK_EQ_U64(test, answerbar_touched(&touch_kit.bar, &touch, &moment, &touch_kit.given), ANSWERBAR_NOTHING);
    touch.number = touch_kit.bar.number;
    moment.person = ANSWERBAR_KIT_ROBIN;
    CHECK_EQ_U64(test, answerbar_touched(&touch_kit.bar, &touch, &moment, &touch_kit.given), ANSWERBAR_NOTHING);
    CHECK(test, answerbar_kit_nothing_given(&touch_kit));
    CHECK_EQ_U64(test, touch_kit.bar.phase, ANSWERBAR_TOUCHING);
}

static void t_a_touch_nobody_asked_for_does_nothing(ctest_t *test) {
    CHECK(test, answerbar_kit_start(&touch_kit, ANSWERBAR_KIT_RELEASE));
    CHECK_EQ_U64(test, answerbar_kit_choose(&touch_kit, 1, 3000), ANSWERBAR_CHOSEN);
    CHECK_EQ_U64(test, answerbar_kit_touch(&touch_kit, 4000, 4000), ANSWERBAR_NOTHING);
    CHECK_EQ_U64(test, answerbar_kit_give(&touch_kit, 1, 4000), ANSWERBAR_TOUCH);
    CHECK_EQ_U64(test, answerbar_kit_touch(&touch_kit, 5000, 5000), ANSWERBAR_GIVEN);
    CHECK_EQ_U64(test, answerbar_kit_touch(&touch_kit, 5000, 5000), ANSWERBAR_NOTHING);
}

static void t_the_work_can_change_between_press_and_touch(ctest_t *test) {
    touch_wait(test);
    answerbar_kit_version(&touch_kit, 2);
    CHECK_EQ_U64(test, answerbar_kit_touch(&touch_kit, 5000, 5000), ANSWERBAR_CHANGED);
    CHECK(test, answerbar_kit_nothing_given(&touch_kit));
    CHECK_EQ_U64(test, touch_kit.bar.phase, ANSWERBAR_STALE);
}

static void t_a_page_that_waits_for_ever_asks_again(ctest_t *test) {
    touch_wait(test);
    CHECK(test, answerbar_kit_show(&touch_kit, 124000));
    CHECK_EQ_U64(test, touch_kit.bar.phase, ANSWERBAR_TOUCHING);
    CHECK(test, answerbar_kit_show(&touch_kit, 124001));
    touch_not_counted(test);
    CHECK_EQ_U64(test, touch_kit.bar.chosen, 1);
}

static bool touch_says(const char *component, const char *words) {
    return answerbar_page_kit(&touch_page, &touch_kit) && strstr(answerbar_page_value(&touch_page, component, "text"), words) != NULL;
}

static void t_a_remark_takes_the_press_back(ctest_t *test) {
    touch_wait(test);
    answerbar_touch touch = {.number = touch_kit.bar.number, .touched = ANSWERBAR_KIT_START + 6000, .good = true};
    touch_kit.decision.remarks = 1;
    CHECK(test, answerbar_kit_show(&touch_kit, 4500));
    CHECK(test, touch_says("answerbar_main_words", "\"Send back with 1 remark\""));
    CHECK(test, touch_says("answerbar_notice_words", "The remarks changed, so nothing was sent."));
    answerbar_moment moment = answerbar_kit_moment(&touch_kit, 6000);
    CHECK_EQ_U64(test, answerbar_touched(&touch_kit.bar, &touch, &moment, &touch_kit.given), ANSWERBAR_NOTHING);
    CHECK_EQ_U64(test, answerbar_kit_touch(&touch_kit, 6000, 6000), ANSWERBAR_NOTHING);
    CHECK(test, answerbar_kit_nothing_given(&touch_kit));
    CHECK_EQ_U64(test, answerbar_kit_give(&touch_kit, 1, 6000), ANSWERBAR_REFUSED);
    CHECK_EQ_U64(test, answerbar_kit_give(&touch_kit, 2, 6000), ANSWERBAR_GIVEN);
    CHECK_EQ_U64(test, touch_kit.given.remarks, 1);
}

static void touch_back(ctest_t *test, uint32_t remarks, const char *words) {
    CHECK(test, answerbar_kit_start(&touch_kit, ANSWERBAR_KIT_RELEASE));
    touch_kit.decision.answers[1].touch = true;
    touch_kit.decision.remarks = 2;
    CHECK(test, answerbar_kit_show(&touch_kit, 0));
    CHECK_EQ_U64(test, answerbar_kit_give(&touch_kit, 2, 4000), ANSWERBAR_TOUCH);
    CHECK(test, answerbar_kit_show(&touch_kit, 4200));
    CHECK_EQ_U64(test, touch_kit.bar.phase, ANSWERBAR_TOUCHING);
    touch_kit.decision.remarks = remarks;
    CHECK(test, answerbar_kit_show(&touch_kit, 4500));
    CHECK(test, touch_says("answerbar_main_words", words));
    CHECK_EQ_U64(test, answerbar_kit_touch(&touch_kit, 6000, 6000), ANSWERBAR_NOTHING);
}

static void t_a_remark_more_or_less_asks_again(ctest_t *test) {
    touch_back(test, 3, "\"Send back with 3 remarks\"");
    touch_back(test, 1, "\"Send back with 1 remark\"");
    touch_back(test, 0, "\"Choose 1 or 2 first\"");
}

static void t_a_remark_while_storing_waits_for_the_next_press(ctest_t *test) {
    touch_wait(test);
    CHECK_EQ_U64(test, answerbar_kit_touch(&touch_kit, 5000, 5000), ANSWERBAR_GIVEN);
    touch_kit.decision.remarks = 1;
    CHECK(test, answerbar_kit_show(&touch_kit, 5500));
    CHECK(test, touch_says("answerbar_main_words", "\"Your answer is being stored\""));
    CHECK_EQ_U64(test, answerbar_kit_stored(&touch_kit, false, 6000), ANSWERBAR_AGAIN);
    CHECK(test, touch_says("answerbar_main_words", "\"Send back with 1 remark\""));
    CHECK_EQ_U64(test, answerbar_kit_give(&touch_kit, 1, 8000), ANSWERBAR_REFUSED);
    CHECK_EQ_U64(test, answerbar_kit_give(&touch_kit, 2, 8000), ANSWERBAR_GIVEN);
}

static void t_what_was_not_stored_is_asked_again(ctest_t *test) {
    touch_wait(test);
    touch_kit.given.number = touch_kit.bar.number;
    CHECK_EQ_U64(test, answerbar_kit_stored(&touch_kit, true, 5000), ANSWERBAR_NOTHING);
    CHECK_EQ_U64(test, answerbar_kit_touch(&touch_kit, 5000, 5000), ANSWERBAR_GIVEN);
    screenasks_number right = touch_kit.given.number;
    touch_kit.given.number = answerbar_kit_number(900);
    CHECK_EQ_U64(test, answerbar_kit_stored(&touch_kit, true, 6000), ANSWERBAR_NOTHING);
    touch_kit.given.number = right;
    CHECK_EQ_U64(test, answerbar_kit_stored(&touch_kit, false, 6000), ANSWERBAR_AGAIN);
    CHECK(test, answerbar_page_kit(&touch_page, &touch_kit));
    CHECK(test, answerbar_page_says(&touch_page, "/answerbar/notice", "Your answer was not stored."));
    CHECK(test, !answerbar_page_anywhere(&touch_page, "Done"));
    CHECK_EQ_U64(test, answerbar_kit_stored(&touch_kit, true, 6500), ANSWERBAR_NOTHING);
    CHECK_EQ_U64(test, answerbar_kit_give(&touch_kit, 1, 8000), ANSWERBAR_TOUCH);
}

CTEST_SUITE("answerbar_touch", {"a_touch_from_before_the_press_does_not_count", t_a_touch_from_before_the_press_does_not_count},
            {"a_touch_from_later_than_now_does_not_count", t_a_touch_from_later_than_now_does_not_count},
            {"a_touch_counts_for_two_minutes", t_a_touch_counts_for_two_minutes},
            {"a_touch_that_failed_does_not_count", t_a_touch_that_failed_does_not_count},
            {"a_touch_of_another_question_or_person_does_nothing", t_a_touch_of_another_question_or_person_does_nothing},
            {"a_touch_nobody_asked_for_does_nothing", t_a_touch_nobody_asked_for_does_nothing},
            {"the_work_can_change_between_press_and_touch", t_the_work_can_change_between_press_and_touch},
            {"a_page_that_waits_for_ever_asks_again", t_a_page_that_waits_for_ever_asks_again},
            {"a_remark_takes_the_press_back", t_a_remark_takes_the_press_back},
            {"a_remark_more_or_less_asks_again", t_a_remark_more_or_less_asks_again},
            {"a_remark_while_storing_waits_for_the_next_press", t_a_remark_while_storing_waits_for_the_next_press},
            {"what_was_not_stored_is_asked_again", t_what_was_not_stored_is_asked_again})
