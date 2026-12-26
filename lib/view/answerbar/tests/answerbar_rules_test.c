#include <string.h>

#include "ctest/ctest.h"
#include "lib/view/answerbar/tests/answerbar_page_kit.h"

static answerbar_kit rules_kit;
static answerbar_page rules_page;

static layout_rc rules_layout(const char *text, bool *fits) {
    static layout tree;
    layout_rc told = layout_read(&tree, core_str_from_cstr(text));
    *fits = answerbar_layout_fits(&tree);
    return told;
}

static bool rules_shown(const char *component, const char *words) {
    if (!answerbar_page_kit(&rules_page, &rules_kit) || !answerbar_page_hangs(&rules_page, core_str_from_cstr(component))) return false;
    return strstr(answerbar_page_value(&rules_page, component, "text"), words) != NULL;
}

static void rules_main(ctest_t *test, const char *ready) {
    CHECK(test, answerbar_page_kit(&rules_page, &rules_kit));
    CHECK(test, answerbar_page_hangs(&rules_page, core_str_from_cstr("answerbar_main")));
    CHECK_EQ_STR(test, answerbar_page_value(&rules_page, "answerbar_main", "@checks"), ready);
    CHECK_EQ_STR(test, answerbar_page_prop(&rules_page, "answerbar_main", "juiShortcut"), "\"Mod+Enter\"");
}

static void rules_untouched(ctest_t *test) {
    CHECK(test, rules_shown("answerbar_main_words", "\"Choose 1"));
    rules_main(test, "false");
    CHECK_EQ_STR(test, answerbar_page_value(&rules_page, "answerbar_main", "action"), "\"\"");
    CHECK(test, !answerbar_page_anywhere(&rules_page, "(chosen)"));
    for (uint32_t slot = 0; slot <= rules_kit.decision.count; slot++) {
        CHECK_EQ_U64(test, answerbar_kit_give(&rules_kit, slot, 5000), ANSWERBAR_REFUSED);
        CHECK(test, answerbar_kit_nothing_given(&rules_kit));
    }
}

static void t_r1_no_answer_is_chosen_beforehand(ctest_t *test) {
    for (answerbar_kit_kind kind = ANSWERBAR_KIT_REVIEW; kind < ANSWERBAR_KIT_KINDS; kind++) {
        CHECK(test, answerbar_kit_start(&rules_kit, kind));
        rules_untouched(test);
        CHECK_EQ_U64(test, answerbar_kit_choose(&rules_kit, 1, 5000), ANSWERBAR_CHOSEN);
        rules_main(test, "true");
        CHECK(test, answerbar_kit_give(&rules_kit, 1, 5000) >= ANSWERBAR_TOUCH);
    }
}

static void rules_change(ctest_t *test) {
    CHECK(test, answerbar_kit_start(&rules_kit, ANSWERBAR_KIT_REVIEW));
    CHECK_EQ_U64(test, answerbar_kit_choose(&rules_kit, 1, 3000), ANSWERBAR_CHOSEN);
    answerbar_kit_version(&rules_kit, 2);
    CHECK_EQ_U64(test, answerbar_kit_give(&rules_kit, 1, 4000), ANSWERBAR_CHANGED);
    CHECK(test, answerbar_kit_nothing_given(&rules_kit));
}

static void t_r2_a_yes_counts_only_for_the_hash_that_was_shown(ctest_t *test) {
    rules_change(test);
    CHECK(test, rules_shown("answerbar_notice_words", "This changed while you looked at it."));
    rules_main(test, "false");
}

static void t_r2_the_newer_work_is_asked_again(ctest_t *test) {
    rules_change(test);
    memcpy(rules_kit.decision.shown, rules_kit.newest, sizeof rules_kit.newest);
    CHECK(test, answerbar_kit_show(&rules_kit, 5000));
    CHECK(test, rules_shown("answerbar_notice_words", "Please look again, then answer."));
    CHECK(test, rules_shown("answerbar_main_words", "Choose 1 to 3 first"));
    CHECK_EQ_U64(test, answerbar_kit_choose(&rules_kit, 1, 9000), ANSWERBAR_CHOSEN);
    CHECK_EQ_U64(test, answerbar_kit_give(&rules_kit, 1, 9000), ANSWERBAR_GIVEN);
    CHECK_EQ_MEM(test, rules_kit.given.shown, sizeof rules_kit.given.shown, rules_kit.newest, sizeof rules_kit.newest);
}

static void t_r2_a_press_from_the_page_before_does_nothing(ctest_t *test) {
    answerbar_press press;
    CHECK(test, answerbar_kit_start(&rules_kit, ANSWERBAR_KIT_REVIEW));
    CHECK_EQ_U64(test, answerbar_kit_choose(&rules_kit, 1, 3000), ANSWERBAR_CHOSEN);
    CHECK(test, answerbar_page_kit(&rules_page, &rules_kit));
    CHECK(test, answerbar_page_tap(&rules_page, "answerbar_main", &press));
    answerbar_kit_version(&rules_kit, 2);
    memcpy(rules_kit.decision.shown, rules_kit.newest, sizeof rules_kit.newest);
    CHECK(test, answerbar_kit_show(&rules_kit, 4000));
    CHECK_EQ_U64(test, answerbar_kit_choose(&rules_kit, 1, 8000), ANSWERBAR_CHOSEN);
    answerbar_moment moment = answerbar_kit_moment(&rules_kit, 9000);
    CHECK_EQ_U64(test, answerbar_take(&rules_kit.bar, &press, &moment, &rules_kit.given), ANSWERBAR_NOTHING);
    CHECK(test, answerbar_kit_nothing_given(&rules_kit));
}

static void t_r3_the_touch_comes_at_the_press(ctest_t *test) {
    CHECK(test, answerbar_kit_start(&rules_kit, ANSWERBAR_KIT_RELEASE));
    CHECK_EQ_U64(test, answerbar_kit_choose(&rules_kit, 1, 3000), ANSWERBAR_CHOSEN);
    CHECK_EQ_U64(test, answerbar_kit_give(&rules_kit, 1, 4000), ANSWERBAR_TOUCH);
    CHECK(test, answerbar_kit_nothing_given(&rules_kit));
    CHECK(test, rules_shown("answerbar_main_words", "\"Touch your passkey\""));
    CHECK_EQ_U64(test, answerbar_kit_touch(&rules_kit, 6000, 6000), ANSWERBAR_GIVEN);
    CHECK_EQ_U64(test, rules_kit.given.touched, ANSWERBAR_KIT_START + 6000);
}

static void t_r3_done_is_said_after_storing(ctest_t *test) {
    CHECK(test, answerbar_kit_start(&rules_kit, ANSWERBAR_KIT_NEWS));
    CHECK_EQ_U64(test, answerbar_kit_choose(&rules_kit, 1, 3000), ANSWERBAR_CHOSEN);
    CHECK_EQ_U64(test, answerbar_kit_give(&rules_kit, 1, 4000), ANSWERBAR_GIVEN);
    CHECK(test, rules_shown("answerbar_main_words", "Your answer is being stored"));
    CHECK(test, !answerbar_page_anywhere(&rules_page, "Done"));
    CHECK_EQ_U64(test, answerbar_kit_stored(&rules_kit, true, 7000), ANSWERBAR_GIVEN);
    CHECK(test, rules_shown("answerbar_main_words", "\"Done: I have read it\""));
}

static void t_r4_a_layout_that_names_the_bar_is_refused(ctest_t *test) {
    bool fits = false;
    CHECK_EQ_U64(test, rules_layout("row(600:tabs(decision),400:tabs(look,answer))", &fits), LAYOUT_OK);
    CHECK(test, fits);
    CHECK_EQ_U64(test, rules_layout("row(600:tabs(decision),400:tabs(look,answerbar))", &fits), LAYOUT_OK);
    CHECK(test, !fits);
    CHECK_EQ_U64(test, rules_layout("tabs(decision,answerbar_2*)", &fits), LAYOUT_OK);
    CHECK(test, !fits);
}

static void t_r4_a_mockup_cannot_draw_a_bar_that_acts(ctest_t *test) {
    static const char *const sources[] = {"m1_answerbar_main", "answerbar", "answerbar_main_words", "ok", "answerbar_main2"};
    answerbar_press press;
    CHECK(test, answerbar_kit_start(&rules_kit, ANSWERBAR_KIT_REVIEW));
    CHECK_EQ_U64(test, answerbar_kit_choose(&rules_kit, 1, 3000), ANSWERBAR_CHOSEN);
    CHECK(test, answerbar_page_kit(&rules_page, &rules_kit));
    CHECK(test, answerbar_page_tap(&rules_page, "answerbar_main", &press));
    for (uint32_t index = 0; index < sizeof sources / sizeof *sources; index++) {
        CHECK(test, !answerbar_page_tap_from(&rules_page, "answerbar_main", sources[index], &press));
        CHECK(test, !press.gives && press.slot == 0);
    }
    CHECK(test, answerbar_page_tap(&rules_page, "answerbar_choose_2", &press));
    CHECK(test, !answerbar_page_tap_from(&rules_page, "answerbar_choose_2", "m1_answerbar_choose_2", &press));
}

static void t_r5_the_first_half_second_does_nothing(ctest_t *test) {
    CHECK(test, answerbar_kit_start(&rules_kit, ANSWERBAR_KIT_REVIEW));
    CHECK_EQ_U64(test, answerbar_kit_choose(&rules_kit, 1, 499), ANSWERBAR_NOTHING);
    CHECK_EQ_U64(test, rules_kit.bar.chosen, 0);
    CHECK_EQ_U64(test, answerbar_kit_choose(&rules_kit, 1, 500), ANSWERBAR_CHOSEN);
    CHECK_EQ_U64(test, answerbar_kit_give(&rules_kit, 1, 2000), ANSWERBAR_GIVEN);
    rules_kit.decision = answerbar_kit_decision(ANSWERBAR_KIT_DRAWINGS);
    rules_kit.decision.remarks = 1;
    CHECK(test, answerbar_kit_show(&rules_kit, 10000));
    CHECK_EQ_U64(test, answerbar_kit_give(&rules_kit, 3, 10499), ANSWERBAR_NOTHING);
    CHECK_EQ_U64(test, rules_kit.bar.notice, ANSWERBAR_NO_NOTICE);
    CHECK_EQ_U64(test, answerbar_kit_give(&rules_kit, 3, 11500), ANSWERBAR_GIVEN);
}

static void rules_button(ctest_t *test, answerbar_kit_kind kind, const char *words, const char *follows) {
    CHECK(test, answerbar_kit_start(&rules_kit, kind));
    CHECK_EQ_U64(test, answerbar_kit_choose(&rules_kit, 1, 1000), ANSWERBAR_CHOSEN);
    rules_main(test, "true");
    CHECK_EQ_STR(test, answerbar_page_value(&rules_page, "answerbar_main_words", "text"), words);
    CHECK_EQ_STR(test, answerbar_page_value(&rules_page, "answerbar_main_follows", "text"), follows);
    CHECK_EQ_STR(test, answerbar_page_prop(&rules_page, "answerbar_main", "child"), "\"answerbar_main_lines\"");
    CHECK_EQ_STR(test, answerbar_page_prop(&rules_page, "answerbar_main_lines", "children"),
                 "[\"answerbar_main_words\",\"answerbar_main_follows\"]");
}

static void t_r6_the_button_names_all_that_follows(ctest_t *test) {
    rules_button(test, ANSWERBAR_KIT_REVIEW, "\"To more people with 1 thing not checked\"",
                 "\"10% next. Everybody only after an owner's yes.\"");
    rules_button(test, ANSWERBAR_KIT_RELEASE, "\"Release to everybody\"",
                 "\"Version 4.12 goes to all 31 cafes now! This cannot be undone. It asks for your passkey.\"");
    rules_kit.decision.answers[0].follows = core_str_from_cstr("");
    CHECK(test, !answerbar_kit_show(&rules_kit, 2000));
}

static void t_the_parts_of_the_bar_stand_in_one_order(ctest_t *test) {
    CHECK(test, answerbar_kit_start(&rules_kit, ANSWERBAR_KIT_REVIEW));
    CHECK(test, answerbar_page_kit(&rules_page, &rules_kit));
    CHECK_EQ_STR(test, answerbar_page_prop(&rules_page, "answerbar", "children"),
                 "[\"answerbar_notice\",\"answerbar_answer_1\",\"answerbar_answer_2\",\"answerbar_answer_3\",\"answerbar_answer_4\","
                 "\"answerbar_answer_5\",\"answerbar_main\",\"answerbar_silence\"]");
}

static void rules_silence(ctest_t *test, const char *words) {
    CHECK(test, answerbar_kit_show(&rules_kit, 0));
    CHECK(test, answerbar_page_kit(&rules_page, &rules_kit));
    CHECK_EQ_STR(test, answerbar_page_value(&rules_page, "answerbar_silence", "text"), words);
}

static void t_r7_silence_never_decides_what_must_wait(ctest_t *test) {
    static const char waits[] = "\"If you say nothing: it waits for you.\"";
    static const uint32_t abouts[] = {ANSWERBAR_ABOUT_MONEY, ANSWERBAR_ABOUT_RIGHTS, ANSWERBAR_ABOUT_DELETION};
    CHECK(test, answerbar_kit_start(&rules_kit, ANSWERBAR_KIT_DRAWINGS));
    rules_silence(test, "\"If you say nothing: drawing 2 is built from 18:00. It can be changed later.\"");
    CHECK(test, !answerbar_waits(&rules_kit.decision));
    for (uint32_t index = 0; index < sizeof abouts / sizeof *abouts; index++) {
        rules_kit.decision.about = abouts[index];
        rules_silence(test, waits);
        CHECK(test, answerbar_waits(&rules_kit.decision));
    }
    rules_kit.decision.about = 0;
    rules_kit.decision.answers[4].lasts = true;
    rules_silence(test, waits);
    rules_kit.decision.answers[4].lasts = false;
    rules_kit.decision.silence = core_str_from_cstr("");
    rules_silence(test, waits);
}

CTEST_SUITE("answerbar_rules", {"r1_no_answer_is_chosen_beforehand", t_r1_no_answer_is_chosen_beforehand},
            {"r2_a_yes_counts_only_for_the_hash_that_was_shown", t_r2_a_yes_counts_only_for_the_hash_that_was_shown},
            {"r2_the_newer_work_is_asked_again", t_r2_the_newer_work_is_asked_again},
            {"r2_a_press_from_the_page_before_does_nothing", t_r2_a_press_from_the_page_before_does_nothing},
            {"r3_the_touch_comes_at_the_press", t_r3_the_touch_comes_at_the_press},
            {"r3_done_is_said_after_storing", t_r3_done_is_said_after_storing},
            {"r4_a_layout_that_names_the_bar_is_refused", t_r4_a_layout_that_names_the_bar_is_refused},
            {"r4_a_mockup_cannot_draw_a_bar_that_acts", t_r4_a_mockup_cannot_draw_a_bar_that_acts},
            {"r5_the_first_half_second_does_nothing", t_r5_the_first_half_second_does_nothing},
            {"r6_the_button_names_all_that_follows", t_r6_the_button_names_all_that_follows},
            {"the_parts_of_the_bar_stand_in_one_order", t_the_parts_of_the_bar_stand_in_one_order},
            {"r7_silence_never_decides_what_must_wait", t_r7_silence_never_decides_what_must_wait})
