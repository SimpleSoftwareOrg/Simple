#include <string.h>

#include "ctest/ctest.h"
#include "lib/view/answerbar/tests/answerbar_page_kit.h"

static answerbar_kit take_kit;
static answerbar_page take_page;

static bool take_warns(const char *words) {
    return answerbar_page_kit(&take_page, &take_kit) && answerbar_page_says(&take_page, "/answerbar/notice", words);
}

static void t_the_answer_says_all_the_caller_needs(ctest_t *test) {
    CHECK(test, answerbar_kit_start(&take_kit, ANSWERBAR_KIT_DRAWINGS));
    screenasks_number number = take_kit.bar.number;
    CHECK_EQ_U64(test, answerbar_kit_choose(&take_kit, 2, 3000), ANSWERBAR_CHOSEN);
    CHECK_EQ_U64(test, answerbar_kit_give(&take_kit, 2, 4000), ANSWERBAR_GIVEN);
    CHECK_EQ_MEM(test, take_kit.given.number.bytes, sizeof number.bytes, number.bytes, sizeof number.bytes);
    CHECK_EQ_MEM(test, take_kit.given.shown, SCREENASKS_HASH_BYTES, take_kit.decision.shown, SCREENASKS_HASH_BYTES);
    CHECK_EQ_U64(test, take_kit.given.person, ANSWERBAR_KIT_ASH);
    CHECK_EQ_U64(test, take_kit.given.work, take_kit.decision.work);
    CHECK_EQ_U64(test, take_kit.given.action, 42);
    CHECK_EQ_U64(test, take_kit.given.slot, 2);
    CHECK_EQ_U64(test, take_kit.given.kind, ANSWERBAR_YES);
    CHECK_EQ_U64(test, take_kit.given.remarks, 0);
    CHECK_EQ_U64(test, take_kit.given.touched, 0);
    CHECK_EQ_U64(test, answerbar_kit_give(&take_kit, 2, 9000), ANSWERBAR_NOTHING);
    CHECK_EQ_U64(test, answerbar_kit_choose(&take_kit, 1, 9000), ANSWERBAR_NOTHING);
}

static void t_an_answer_that_was_not_offered_is_refused(ctest_t *test) {
    CHECK(test, answerbar_kit_start(&take_kit, ANSWERBAR_KIT_REVIEW));
    CHECK_EQ_U64(test, answerbar_kit_choose(&take_kit, 4, 3000), ANSWERBAR_REFUSED);
    CHECK_EQ_U64(test, answerbar_kit_choose(&take_kit, 0, 3000), ANSWERBAR_REFUSED);
    CHECK_EQ_U64(test, answerbar_kit_give(&take_kit, 4, 3000), ANSWERBAR_REFUSED);
    CHECK_EQ_U64(test, take_kit.bar.chosen, 0);
    CHECK_EQ_U64(test, answerbar_kit_choose(&take_kit, 3, 3000), ANSWERBAR_CHOSEN);
    CHECK_EQ_U64(test, answerbar_kit_give(&take_kit, 1, 4000), ANSWERBAR_REFUSED);
    CHECK_EQ_U64(test, answerbar_kit_give(&take_kit, 3, 4000), ANSWERBAR_GIVEN);
}

static void t_a_person_can_choose_again(ctest_t *test) {
    CHECK(test, answerbar_kit_start(&take_kit, ANSWERBAR_KIT_QUESTION));
    CHECK_EQ_U64(test, answerbar_kit_choose(&take_kit, 1, 3000), ANSWERBAR_CHOSEN);
    CHECK_EQ_U64(test, answerbar_kit_choose(&take_kit, 2, 3500), ANSWERBAR_CHOSEN);
    CHECK_EQ_U64(test, answerbar_kit_give(&take_kit, 2, 3600), ANSWERBAR_GIVEN);
    CHECK_EQ_U64(test, take_kit.given.action, 42);
}

static void t_remarks_make_it_send_back(ctest_t *test) {
    CHECK(test, answerbar_kit_start(&take_kit, ANSWERBAR_KIT_REVIEW));
    CHECK_EQ_U64(test, answerbar_kit_choose(&take_kit, 1, 3000), ANSWERBAR_CHOSEN);
    take_kit.decision.remarks = 1;
    CHECK(test, answerbar_kit_show(&take_kit, 3500));
    CHECK(test, answerbar_page_kit(&take_page, &take_kit));
    CHECK(test, answerbar_page_says(&take_page, "/answerbar/main", "{\"words\":\"Send back with 1 remark\""));
    CHECK(test, answerbar_page_says(&take_page, "/answerbar/answer_1", "\"ready\":false"));
    take_kit.decision.remarks = 2;
    CHECK(test, answerbar_kit_show(&take_kit, 4000));
    CHECK(test, answerbar_page_kit(&take_page, &take_kit));
    CHECK(test, answerbar_page_says(&take_page, "/answerbar/main", "{\"words\":\"Send back with 2 remarks\""));
    CHECK(test, answerbar_page_says(&take_page, "/answerbar/main", "\"ready\":true"));
    CHECK_EQ_U64(test, answerbar_kit_choose(&take_kit, 1, 4500), ANSWERBAR_REFUSED);
    CHECK_EQ_U64(test, answerbar_kit_give(&take_kit, 1, 4500), ANSWERBAR_REFUSED);
    CHECK_EQ_U64(test, answerbar_kit_give(&take_kit, 2, 4500), ANSWERBAR_GIVEN);
    CHECK_EQ_U64(test, take_kit.given.kind, ANSWERBAR_BACK);
    CHECK_EQ_U64(test, take_kit.given.remarks, 2);
}

static void t_a_button_with_older_remarks_does_nothing(ctest_t *test) {
    answerbar_press press;
    CHECK(test, answerbar_kit_start(&take_kit, ANSWERBAR_KIT_REVIEW));
    take_kit.decision.remarks = 1;
    CHECK(test, answerbar_kit_show(&take_kit, 1000));
    CHECK(test, answerbar_page_kit(&take_page, &take_kit));
    CHECK(test, answerbar_page_tap(&take_page, "answerbar_main", &press));
    take_kit.decision.remarks = 2;
    CHECK(test, answerbar_kit_show(&take_kit, 2000));
    answerbar_moment moment = answerbar_kit_moment(&take_kit, 3000);
    CHECK_EQ_U64(test, answerbar_take(&take_kit.bar, &press, &moment, &take_kit.given), ANSWERBAR_NOTHING);
    CHECK(test, answerbar_kit_nothing_given(&take_kit));
    CHECK(test, answerbar_page_kit(&take_page, &take_kit));
    CHECK(test, answerbar_page_tap(&take_page, "answerbar_main", &press));
    CHECK_EQ_U64(test, answerbar_take(&take_kit.bar, &press, &moment, &take_kit.given), ANSWERBAR_GIVEN);
}

static void t_when_the_remarks_are_gone_only_a_choice_counts(ctest_t *test) {
    CHECK(test, answerbar_kit_start(&take_kit, ANSWERBAR_KIT_REVIEW));
    take_kit.decision.remarks = 1;
    CHECK(test, answerbar_kit_show(&take_kit, 1000));
    take_kit.decision.remarks = 0;
    CHECK(test, answerbar_kit_show(&take_kit, 2000));
    CHECK_EQ_U64(test, answerbar_kit_give(&take_kit, 2, 3000), ANSWERBAR_REFUSED);
    CHECK_EQ_U64(test, answerbar_kit_choose(&take_kit, 3, 3000), ANSWERBAR_CHOSEN);
    take_kit.decision.remarks = 1;
    CHECK(test, answerbar_kit_show(&take_kit, 3000));
    take_kit.decision.remarks = 0;
    CHECK(test, answerbar_kit_show(&take_kit, 3000));
    CHECK_EQ_U64(test, answerbar_kit_give(&take_kit, 3, 4000), ANSWERBAR_GIVEN);
}

static void t_a_quick_yes_is_asked_once_more(ctest_t *test) {
    CHECK(test, answerbar_kit_start(&take_kit, ANSWERBAR_KIT_REVIEW));
    CHECK_EQ_U64(test, answerbar_kit_choose(&take_kit, 1, 600), ANSWERBAR_CHOSEN);
    CHECK_EQ_U64(test, answerbar_kit_give(&take_kit, 1, 1499), ANSWERBAR_AGAIN);
    CHECK(test, take_warns("That was very quick"));
    CHECK_EQ_U64(test, answerbar_kit_give(&take_kit, 1, 2999), ANSWERBAR_GIVEN);
    CHECK(test, take_warns("[]"));
}

static void t_a_page_that_stood_long_asks_once_more(ctest_t *test) {
    CHECK(test, answerbar_kit_start(&take_kit, ANSWERBAR_KIT_REVIEW));
    CHECK_EQ_U64(test, answerbar_kit_choose(&take_kit, 1, 3000), ANSWERBAR_CHOSEN);
    screenasks_number old = take_kit.bar.number;
    CHECK_EQ_U64(test, answerbar_kit_give(&take_kit, 1, 300001), ANSWERBAR_AGAIN);
    CHECK(test, take_warns("This stood open for a long time"));
    CHECK(test, memcmp(&old, &take_kit.bar.number, sizeof old) != 0);
    CHECK_EQ_U64(test, answerbar_kit_give(&take_kit, 1, 302000), ANSWERBAR_GIVEN);
}

static void t_showing_or_choosing_keeps_a_long_page_alive(ctest_t *test) {
    CHECK(test, answerbar_kit_start(&take_kit, ANSWERBAR_KIT_REVIEW));
    CHECK_EQ_U64(test, answerbar_kit_choose(&take_kit, 1, 400000), ANSWERBAR_CHOSEN);
    CHECK(test, answerbar_kit_show(&take_kit, 800000));
    CHECK_EQ_U64(test, take_kit.bar.chosen, 1);
    CHECK_EQ_U64(test, answerbar_kit_give(&take_kit, 1, 802000), ANSWERBAR_GIVEN);
    CHECK(test, answerbar_kit_start(&take_kit, ANSWERBAR_KIT_REVIEW));
    CHECK_EQ_U64(test, answerbar_kit_choose(&take_kit, 1, 400000), ANSWERBAR_CHOSEN);
    CHECK_EQ_U64(test, answerbar_kit_give(&take_kit, 1, 402000), ANSWERBAR_GIVEN);
}

static void t_only_the_person_on_the_page_can_press(ctest_t *test) {
    CHECK(test, answerbar_kit_start(&take_kit, ANSWERBAR_KIT_REVIEW));
    answerbar_press press = {.number = take_kit.bar.number, .slot = 1};
    answerbar_moment moment = answerbar_kit_moment(&take_kit, 3000);
    moment.person = ANSWERBAR_KIT_ROBIN;
    CHECK_EQ_U64(test, answerbar_take(&take_kit.bar, &press, &moment, &take_kit.given), ANSWERBAR_NOTHING);
    press.number = answerbar_kit_number(900);
    moment.person = ANSWERBAR_KIT_ASH;
    CHECK_EQ_U64(test, answerbar_take(&take_kit.bar, &press, &moment, &take_kit.given), ANSWERBAR_NOTHING);
    CHECK_EQ_U64(test, take_kit.bar.chosen, 0);
}

static void t_a_clock_that_ran_back_does_nothing(ctest_t *test) {
    CHECK(test, answerbar_kit_start(&take_kit, ANSWERBAR_KIT_REVIEW));
    CHECK(test, answerbar_kit_show(&take_kit, 0));
    answerbar_press press = {.number = take_kit.bar.number, .slot = 1};
    answerbar_moment moment = answerbar_kit_moment(&take_kit, 0);
    moment.now -= 1;
    CHECK_EQ_U64(test, answerbar_take(&take_kit.bar, &press, &moment, &take_kit.given), ANSWERBAR_NOTHING);
}

static void t_a_new_reader_starts_anew(ctest_t *test) {
    CHECK(test, answerbar_kit_start(&take_kit, ANSWERBAR_KIT_REVIEW));
    CHECK_EQ_U64(test, answerbar_kit_choose(&take_kit, 1, 3000), ANSWERBAR_CHOSEN);
    answerbar_moment moment = answerbar_kit_moment(&take_kit, 4000);
    moment.person = ANSWERBAR_KIT_ROBIN;
    CHECK(test, answerbar_show(&take_kit.bar, &take_kit.decision, &moment));
    CHECK_EQ_U64(test, take_kit.bar.chosen, 0);
    CHECK_EQ_U64(test, take_kit.bar.person, ANSWERBAR_KIT_ROBIN);
    CHECK(test, take_warns("[]"));
}

static void t_an_answered_question_stays_answered(ctest_t *test) {
    CHECK(test, answerbar_kit_start(&take_kit, ANSWERBAR_KIT_REVIEW));
    CHECK_EQ_U64(test, answerbar_kit_choose(&take_kit, 1, 3000), ANSWERBAR_CHOSEN);
    CHECK_EQ_U64(test, answerbar_kit_give(&take_kit, 1, 4000), ANSWERBAR_GIVEN);
    CHECK(test, answerbar_kit_show(&take_kit, 5000));
    CHECK_EQ_U64(test, take_kit.bar.phase, ANSWERBAR_STORING);
    CHECK_EQ_U64(test, answerbar_kit_stored(&take_kit, true, 5000), ANSWERBAR_GIVEN);
    CHECK(test, answerbar_kit_show(&take_kit, 6000));
    CHECK_EQ_U64(test, take_kit.bar.phase, ANSWERBAR_DONE);
    answerbar_kit_version(&take_kit, 2);
    memcpy(take_kit.decision.shown, take_kit.newest, sizeof take_kit.newest);
    CHECK(test, answerbar_kit_show(&take_kit, 7000));
    CHECK_EQ_U64(test, take_kit.bar.phase, ANSWERBAR_ASKING);
    CHECK(test, take_warns("[]"));
}

static void t_a_page_that_comes_too_late_is_asked_again(ctest_t *test) {
    CHECK(test, answerbar_kit_start(&take_kit, ANSWERBAR_KIT_REVIEW));
    CHECK_EQ_U64(test, answerbar_kit_choose(&take_kit, 1, 3000), ANSWERBAR_CHOSEN);
    answerbar_kit_version(&take_kit, 2);
    CHECK_EQ_U64(test, answerbar_kit_give(&take_kit, 1, 4000), ANSWERBAR_CHANGED);
    CHECK(test, answerbar_kit_show(&take_kit, 5000));
    CHECK_EQ_U64(test, take_kit.bar.phase, ANSWERBAR_ASKING);
    CHECK_EQ_U64(test, answerbar_kit_choose(&take_kit, 1, 8000), ANSWERBAR_CHOSEN);
    CHECK_EQ_U64(test, answerbar_kit_give(&take_kit, 1, 8000), ANSWERBAR_CHANGED);
}

static void t_another_decision_comes_without_a_warning(ctest_t *test) {
    CHECK(test, answerbar_kit_start(&take_kit, ANSWERBAR_KIT_REVIEW));
    take_kit.decision = answerbar_kit_decision(ANSWERBAR_KIT_QUESTION);
    CHECK(test, answerbar_kit_show(&take_kit, 3000));
    CHECK(test, take_warns("[]"));
}

static void t_closing_ends_the_question(ctest_t *test) {
    CHECK(test, answerbar_kit_start(&take_kit, ANSWERBAR_KIT_REVIEW));
    screenasks_press press = {.number = take_kit.bar.number, .person = ANSWERBAR_KIT_ASH, .now = ANSWERBAR_KIT_START + 3000};
    screenasks_question held;
    CHECK(test, screenasks_look(&take_kit.book, &press, &held));
    answerbar_moment moment = answerbar_kit_moment(&take_kit, 3000);
    answerbar_close(&take_kit.bar, &moment);
    CHECK(test, !screenasks_look(&take_kit.book, &press, &held));
    CHECK_EQ_U64(test, take_kit.bar.phase, ANSWERBAR_EMPTY);
    CHECK(test, answerbar_page_draw(&take_page, &take_kit.bar, NULL) == A2UI_VIEW_OK);
    CHECK(test, answerbar_page_says(&take_page, "/answerbar/main", "{\"words\":\"No question waits here\""));
    CHECK_EQ_STR(test, answerbar_page_data(&take_page, "/answerbar/silence"), "\"\"");
}

CTEST_SUITE("answerbar_take", {"the_answer_says_all_the_caller_needs", t_the_answer_says_all_the_caller_needs},
            {"an_answer_that_was_not_offered_is_refused", t_an_answer_that_was_not_offered_is_refused},
            {"a_person_can_choose_again", t_a_person_can_choose_again}, {"remarks_make_it_send_back", t_remarks_make_it_send_back},
            {"a_button_with_older_remarks_does_nothing", t_a_button_with_older_remarks_does_nothing},
            {"when_the_remarks_are_gone_only_a_choice_counts", t_when_the_remarks_are_gone_only_a_choice_counts},
            {"a_quick_yes_is_asked_once_more", t_a_quick_yes_is_asked_once_more},
            {"a_page_that_stood_long_asks_once_more", t_a_page_that_stood_long_asks_once_more},
            {"showing_or_choosing_keeps_a_long_page_alive", t_showing_or_choosing_keeps_a_long_page_alive},
            {"only_the_person_on_the_page_can_press", t_only_the_person_on_the_page_can_press},
            {"a_clock_that_ran_back_does_nothing", t_a_clock_that_ran_back_does_nothing},
            {"a_new_reader_starts_anew", t_a_new_reader_starts_anew},
            {"an_answered_question_stays_answered", t_an_answered_question_stays_answered},
            {"a_page_that_comes_too_late_is_asked_again", t_a_page_that_comes_too_late_is_asked_again},
            {"another_decision_comes_without_a_warning", t_another_decision_comes_without_a_warning},
            {"closing_ends_the_question", t_closing_ends_the_question})
