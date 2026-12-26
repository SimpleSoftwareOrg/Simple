#include <string.h>

#include "ctest/ctest.h"
#include "lib/view/answerbar/tests/answerbar_page_kit.h"

static answerbar_kit sound_kit;
static answerbar_page sound_page;
static char sound_words[ANSWERBAR_FOLLOWS_MAX + 1];

static core_str_t sound_long(size_t bytes) {
    memset(sound_words, 'w', sizeof sound_words);
    return (core_str_t){.ptr = sound_words, .len = bytes};
}

static bool sound_shows(const answerbar_decision *decision) {
    bool started = answerbar_kit_start(&sound_kit, ANSWERBAR_KIT_NEWS);
    sound_kit.decision = *decision;
    bool shown = answerbar_kit_show(&sound_kit, 1000);
    return started && shown && sound_kit.bar.phase == ANSWERBAR_ASKING;
}

static void t_the_number_of_answers_is_one_to_five(ctest_t *test) {
    answerbar_decision decision = answerbar_kit_decision(ANSWERBAR_KIT_DRAWINGS);
    CHECK(test, sound_shows(&decision));
    decision.count = 6;
    CHECK(test, !sound_shows(&decision));
    decision.count = 0;
    CHECK(test, !sound_shows(&decision));
    CHECK_EQ_U64(test, sound_kit.bar.phase, ANSWERBAR_EMPTY);
}

static void t_words_that_cannot_be_read_are_refused(ctest_t *test) {
    static answerbar_decision decision;
    static const char *const bad[] = {"", " ", "Yes ", "Yes\nno", "Yes\x7f", "Yes\xff", "Ye\u200bs", "Yes\u202eno", "Send back"};
    static const char *const good[] = {"Да, на повече хора", "Yes \u2705", "\"Yes\" \\ 1"};
    for (uint32_t index = 0; index < sizeof bad / sizeof *bad; index++) {
        decision = answerbar_kit_decision(ANSWERBAR_KIT_REVIEW);
        decision.answers[0].words = core_str_from_cstr(bad[index]);
        CHECK(test, !sound_shows(&decision));
        decision = answerbar_kit_decision(ANSWERBAR_KIT_REVIEW);
        decision.answers[2].follows = core_str_from_cstr(bad[index]);
        CHECK_EQ_U64(test, sound_shows(&decision), index + 1 == sizeof bad / sizeof *bad);
    }
    for (uint32_t index = 0; index < sizeof good / sizeof *good; index++) {
        decision = answerbar_kit_decision(ANSWERBAR_KIT_REVIEW);
        decision.answers[0].words = core_str_from_cstr(good[index]);
        CHECK(test, sound_shows(&decision));
    }
}

static void t_words_have_a_longest_length(ctest_t *test) {
    static answerbar_decision decision;
    decision = answerbar_kit_decision(ANSWERBAR_KIT_REVIEW);
    decision.answers[0].words = sound_long(80);
    CHECK(test, sound_shows(&decision));
    decision.answers[0].words = sound_long(81);
    CHECK(test, !sound_shows(&decision));
    decision = answerbar_kit_decision(ANSWERBAR_KIT_REVIEW);
    decision.answers[0].follows = sound_long(160);
    CHECK(test, sound_shows(&decision));
    decision.answers[0].follows = sound_long(161);
    CHECK(test, !sound_shows(&decision));
    decision = answerbar_kit_decision(ANSWERBAR_KIT_REVIEW);
    decision.silence = sound_long(160);
    CHECK(test, sound_shows(&decision));
    decision.silence = sound_long(161);
    CHECK(test, !sound_shows(&decision));
}

static void t_numbers_out_of_range_are_refused(ctest_t *test) {
    answerbar_decision decision = answerbar_kit_decision(ANSWERBAR_KIT_REVIEW);
    decision.remarks = 999;
    decision.unchecked = 999;
    decision.about = ANSWERBAR_ABOUT_ALL;
    CHECK(test, sound_shows(&decision));
    decision.remarks = 1000;
    CHECK(test, !sound_shows(&decision));
    decision.remarks = 0;
    decision.unchecked = 1000;
    CHECK(test, !sound_shows(&decision));
    decision.unchecked = 0;
    decision.about = ANSWERBAR_ABOUT_ALL + 1;
    CHECK(test, !sound_shows(&decision));
}

static void t_a_forgotten_hash_is_refused(ctest_t *test) {
    answerbar_decision decision = answerbar_kit_decision(ANSWERBAR_KIT_REVIEW);
    memset(decision.shown, 0, sizeof decision.shown);
    CHECK(test, !sound_shows(&decision));
}

static void t_remarks_need_one_way_back(ctest_t *test) {
    answerbar_decision decision = answerbar_kit_decision(ANSWERBAR_KIT_QUESTION);
    CHECK(test, sound_shows(&decision));
    decision.remarks = 1;
    CHECK(test, !sound_shows(&decision));
    decision.answers[0].kind = ANSWERBAR_BACK;
    CHECK(test, sound_shows(&decision));
    decision.answers[1].kind = ANSWERBAR_BACK;
    CHECK(test, !sound_shows(&decision));
}

static void t_a_refused_decision_ends_the_one_before(ctest_t *test) {
    CHECK(test, answerbar_kit_start(&sound_kit, ANSWERBAR_KIT_REVIEW));
    screenasks_press press = {.number = sound_kit.bar.number, .person = ANSWERBAR_KIT_ASH, .now = ANSWERBAR_KIT_START + 3000};
    screenasks_question held;
    sound_kit.decision.count = 0;
    CHECK(test, !answerbar_kit_show(&sound_kit, 3000));
    CHECK(test, !screenasks_look(&sound_kit.book, &press, &held));
    CHECK_EQ_U64(test, sound_kit.bar.phase, ANSWERBAR_EMPTY);
}

static void t_without_a_number_or_a_person_there_is_no_question(ctest_t *test) {
    CHECK(test, answerbar_kit_start(&sound_kit, ANSWERBAR_KIT_REVIEW));
    sound_kit.decision = answerbar_kit_decision(ANSWERBAR_KIT_QUESTION);
    answerbar_moment moment = answerbar_kit_moment(&sound_kit, 1000);
    moment.fresh = (screenasks_number){0};
    CHECK(test, !answerbar_show(&sound_kit.bar, &sound_kit.decision, &moment));
    CHECK_EQ_U64(test, sound_kit.bar.phase, ANSWERBAR_EMPTY);
    moment = answerbar_kit_moment(&sound_kit, 1000);
    moment.person = 0;
    CHECK(test, !answerbar_show(&sound_kit.bar, &sound_kit.decision, &moment));
}

static void sound_asks_again(ctest_t *test, const answerbar_decision *changed) {
    CHECK(test, answerbar_kit_start(&sound_kit, ANSWERBAR_KIT_REVIEW));
    CHECK_EQ_U64(test, answerbar_kit_choose(&sound_kit, 1, 3000), ANSWERBAR_CHOSEN);
    CHECK(test, answerbar_page_draw(&sound_page, &sound_kit.bar, changed) == A2UI_VIEW_BAD_ARG);
    sound_kit.decision = *changed;
    CHECK(test, answerbar_kit_show(&sound_kit, 4000));
    CHECK_EQ_U64(test, sound_kit.bar.chosen, 0);
    CHECK_EQ_U64(test, sound_kit.bar.notice, ANSWERBAR_WORK_CHANGED);
}

static void t_every_part_of_an_offer_is_what_was_seen(ctest_t *test) {
    static answerbar_decision changed[10];
    uint32_t count = sizeof changed / sizeof *changed;
    for (uint32_t index = 0; index < count; index++) changed[index] = answerbar_kit_decision(ANSWERBAR_KIT_REVIEW);
    changed[0].answers[0].words = core_str_from_cstr("To more person");
    changed[1].answers[0].follows = core_str_from_cstr("20% next. Everybody only after an owner's yes");
    changed[2].answers[0].action = 99;
    changed[3].answers[2].kind = ANSWERBAR_YES;
    changed[4].answers[0].lasts = true;
    changed[5].answers[0].touch = true;
    changed[6].unchecked = 2;
    changed[7].about = ANSWERBAR_ABOUT_RIGHTS;
    changed[8].count = 2;
    changed[9].shown[31] = 0x12;
    for (uint32_t index = 0; index < count; index++) sound_asks_again(test, &changed[index]);
}

static void t_other_words_about_silence_change_no_answer(ctest_t *test) {
    CHECK(test, answerbar_kit_start(&sound_kit, ANSWERBAR_KIT_DRAWINGS));
    CHECK_EQ_U64(test, answerbar_kit_choose(&sound_kit, 1, 3000), ANSWERBAR_CHOSEN);
    sound_kit.decision.silence = core_str_from_cstr("drawing 2 is built in 5 minutes.");
    CHECK(test, answerbar_kit_show(&sound_kit, 4000));
    CHECK_EQ_U64(test, sound_kit.bar.chosen, 1);
    CHECK(test, answerbar_page_kit(&sound_page, &sound_kit));
    CHECK(test, answerbar_page_says(&sound_page, "/answerbar/silence", "in 5 minutes."));
}

CTEST_SUITE("answerbar_sound", {"the_number_of_answers_is_one_to_five", t_the_number_of_answers_is_one_to_five},
            {"words_that_cannot_be_read_are_refused", t_words_that_cannot_be_read_are_refused},
            {"words_have_a_longest_length", t_words_have_a_longest_length},
            {"numbers_out_of_range_are_refused", t_numbers_out_of_range_are_refused},
            {"a_forgotten_hash_is_refused", t_a_forgotten_hash_is_refused},
            {"remarks_need_one_way_back", t_remarks_need_one_way_back},
            {"a_refused_decision_ends_the_one_before", t_a_refused_decision_ends_the_one_before},
            {"without_a_number_or_a_person_there_is_no_question", t_without_a_number_or_a_person_there_is_no_question},
            {"every_part_of_an_offer_is_what_was_seen", t_every_part_of_an_offer_is_what_was_seen},
            {"other_words_about_silence_change_no_answer", t_other_words_about_silence_change_no_answer})
