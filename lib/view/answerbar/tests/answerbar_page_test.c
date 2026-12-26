#include <string.h>

#include "ctest/ctest.h"
#include "lib/view/answerbar/tests/answerbar_page_kit.h"

static answerbar_kit page_kit;
static answerbar_page page_before;
static answerbar_page page_after;
static char page_long[ANSWERBAR_ANSWERS_MAX][ANSWERBAR_FOLLOWS_MAX];

static bool page_has(const answerbar_page *page, core_str_t name) {
    for (size_t index = 0; index < page->surface.comp_count; index++) {
        if (core_str_eq(page->comps[index].comp_id, name)) return true;
    }
    return false;
}

static void page_next(ctest_t *test, answerbar_kit_kind first, answerbar_kit_kind second) {
    CHECK(test, answerbar_kit_start(&page_kit, first));
    CHECK(test, answerbar_page_kit(&page_before, &page_kit));
    page_kit.decision = answerbar_kit_decision(second);
    CHECK(test, answerbar_kit_show(&page_kit, 9000));
    CHECK(test, answerbar_page_kit(&page_after, &page_kit));
    for (size_t index = 0; index < page_before.surface.comp_count; index++) {
        CHECK(test, page_has(&page_after, page_before.comps[index].comp_id));
    }
    const char *change = answerbar_page_change(&page_before, &page_after);
    CHECK_EQ_U64(test, strstr(change, "updateDataModel") != NULL, first != second);
    CHECK(test, strstr(change, "deleteSurface") == NULL);
    CHECK(test, strstr(change, "updateComponents") == NULL);
    CHECK(test, strstr(change, "null") == NULL);
}

static void t_the_next_decision_keeps_the_page(ctest_t *test) {
    for (answerbar_kit_kind first = ANSWERBAR_KIT_REVIEW; first < ANSWERBAR_KIT_KINDS; first++) {
        for (answerbar_kit_kind second = ANSWERBAR_KIT_REVIEW; second < ANSWERBAR_KIT_KINDS; second++) page_next(test, first, second);
    }
}

static void t_a_place_without_an_answer_is_empty(ctest_t *test) {
    CHECK(test, answerbar_kit_start(&page_kit, ANSWERBAR_KIT_REVIEW));
    CHECK(test, answerbar_page_kit(&page_after, &page_kit));
    CHECK(test, answerbar_page_says(&page_after, "/answerbar/answer_3", "[{\"id\":\"3\",\"words\":\"3. Ask\""));
    CHECK_EQ_STR(test, answerbar_page_data(&page_after, "/answerbar/answer_4"), "[]");
    CHECK_EQ_STR(test, answerbar_page_data(&page_after, "/answerbar/answer_5"), "[]");
}

static void t_the_button_names_the_places_to_choose_from(ctest_t *test) {
    static const char *const words[ANSWERBAR_KIT_KINDS] = {"\"Choose 1 to 3 first\"", "\"Choose 1 or 2 first\"", "\"Choose 1 to 5 first\"",
                                                           "\"Choose 1 or 2 first\"", "\"Choose 1 first\""};
    for (answerbar_kit_kind kind = ANSWERBAR_KIT_REVIEW; kind < ANSWERBAR_KIT_KINDS; kind++) {
        CHECK(test, answerbar_kit_start(&page_kit, kind));
        CHECK(test, answerbar_page_kit(&page_after, &page_kit));
        CHECK(test, answerbar_page_says(&page_after, "/answerbar/main", words[kind]));
    }
}

static void t_what_is_unchecked_stands_only_in_a_yes(ctest_t *test) {
    CHECK(test, answerbar_kit_start(&page_kit, ANSWERBAR_KIT_REVIEW));
    page_kit.decision.unchecked = 2;
    CHECK(test, answerbar_kit_show(&page_kit, 0));
    CHECK_EQ_U64(test, answerbar_kit_choose(&page_kit, 1, 1000), ANSWERBAR_CHOSEN);
    CHECK(test, answerbar_page_kit(&page_after, &page_kit));
    CHECK(test, answerbar_page_says(&page_after, "/answerbar/main", "\"To more people with 2 things not checked\""));
    CHECK(test, answerbar_page_says(&page_after, "/answerbar/answer_1", "\"1. To more people (chosen)\""));
    CHECK_EQ_U64(test, answerbar_kit_choose(&page_kit, 3, 1000), ANSWERBAR_CHOSEN);
    CHECK(test, answerbar_page_kit(&page_after, &page_kit));
    CHECK(test, answerbar_page_says(&page_after, "/answerbar/main", "{\"words\":\"Ask\""));
    CHECK(test, answerbar_page_says(&page_after, "/answerbar/answer_1", "\"1. To more people\""));
}

static void t_every_part_hangs_on_the_page(ctest_t *test) {
    CHECK(test, answerbar_kit_start(&page_kit, ANSWERBAR_KIT_REVIEW));
    CHECK(test, answerbar_page_kit(&page_after, &page_kit));
    for (size_t index = 0; index < page_after.surface.comp_count; index++) {
        CHECK(test, answerbar_page_hangs(&page_after, page_after.comps[index].comp_id));
    }
}

static void page_button(ctest_t *test, uint32_t slot, bool ready) {
    static const char *const names[] = {"answerbar_choose_1", "answerbar_choose_2", "answerbar_choose_3", "answerbar_choose_4", "answerbar_choose_5"};
    static const char *const keys[] = {"\"1\"", "\"2\"", "\"3\"", "\"4\"", "\"5\""};
    const char *name = names[slot - 1];
    answerbar_press press = {0};
    CHECK_EQ_STR(test, answerbar_page_value(&page_after, name, "@checks"), ready ? "true" : "false");
    CHECK_EQ_U64(test, answerbar_page_tap(&page_after, name, &press), ready);
    CHECK_EQ_U64(test, press.slot, ready ? slot : 0);
    CHECK(test, !press.gives);
    CHECK_EQ_STR(test, answerbar_page_prop(&page_after, name, "juiShortcut"), keys[slot - 1]);
    CHECK_EQ_STR(test, answerbar_page_prop(&page_after, name, "child"), "\"answerbar_lines\"");
}

static void t_every_answer_has_its_own_button(ctest_t *test) {
    CHECK(test, answerbar_kit_start(&page_kit, ANSWERBAR_KIT_DRAWINGS));
    CHECK(test, answerbar_page_kit(&page_after, &page_kit));
    for (uint32_t slot = 1; slot <= ANSWERBAR_ANSWERS_MAX; slot++) page_button(test, slot, true);
    CHECK_EQ_STR(test, answerbar_page_value(&page_after, "answerbar_words", "text"), "\"1. Build 1\"");
    CHECK_EQ_STR(test, answerbar_page_value(&page_after, "answerbar_follows", "text"), "\"The list with a small map is built, about 2 hours.\"");
    page_kit.decision.remarks = 1;
    CHECK(test, answerbar_kit_show(&page_kit, 1000));
    CHECK(test, answerbar_page_kit(&page_after, &page_kit));
    for (uint32_t slot = 1; slot <= ANSWERBAR_ANSWERS_MAX; slot++) page_button(test, slot, slot == 3);
}

static void t_a_tap_on_the_page_becomes_the_answer(ctest_t *test) {
    answerbar_press press;
    CHECK(test, answerbar_kit_start(&page_kit, ANSWERBAR_KIT_DRAWINGS));
    CHECK(test, answerbar_page_kit(&page_after, &page_kit));
    CHECK(test, answerbar_page_tap(&page_after, "answerbar_choose_5", &press));
    answerbar_moment moment = answerbar_kit_moment(&page_kit, 1000);
    CHECK_EQ_U64(test, answerbar_take(&page_kit.bar, &press, &moment, &page_kit.given), ANSWERBAR_CHOSEN);
    CHECK(test, answerbar_page_kit(&page_after, &page_kit));
    CHECK(test, answerbar_page_tap(&page_after, "answerbar_main", &press));
    moment = answerbar_kit_moment(&page_kit, 2000);
    CHECK_EQ_U64(test, answerbar_take(&page_kit.bar, &press, &moment, &page_kit.given), ANSWERBAR_GIVEN);
    CHECK_EQ_U64(test, page_kit.given.slot, 5);
}

static void t_a_grey_button_sends_nothing(ctest_t *test) {
    answerbar_press press;
    CHECK(test, answerbar_kit_start(&page_kit, ANSWERBAR_KIT_DRAWINGS));
    CHECK(test, answerbar_page_kit(&page_after, &page_kit));
    CHECK(test, !answerbar_page_tap(&page_after, "answerbar_main", &press));
    CHECK_EQ_STR(test, answerbar_page_value(&page_after, "answerbar_main", "action"), "\"\"");
    CHECK_EQ_U64(test, answerbar_kit_choose(&page_kit, 5, 1000), ANSWERBAR_CHOSEN);
    CHECK_EQ_U64(test, answerbar_kit_give(&page_kit, 5, 2000), ANSWERBAR_GIVEN);
    CHECK(test, answerbar_page_kit(&page_after, &page_kit));
    CHECK(test, !answerbar_page_tap(&page_after, "answerbar_choose_5", &press));
    CHECK_EQ_STR(test, answerbar_page_value(&page_after, "answerbar_choose_5", "action"), "\"\"");
    CHECK(test, !answerbar_page_tap(&page_after, "answerbar_main", &press));
}

static void t_the_largest_bar_fits(ctest_t *test) {
    CHECK(test, answerbar_kit_start(&page_kit, ANSWERBAR_KIT_DRAWINGS));
    memset(page_long, '"', sizeof page_long);
    for (uint32_t index = 0; index < ANSWERBAR_ANSWERS_MAX; index++) {
        page_long[index][0] = "12345"[index];
        answerbar_answer *answer = &page_kit.decision.answers[index];
        *answer = (answerbar_answer){.kind = ANSWERBAR_YES, .lasts = true, .touch = true};
        answer->words = (core_str_t){.ptr = page_long[index], .len = ANSWERBAR_WORDS_MAX};
        answer->follows = (core_str_t){.ptr = page_long[index], .len = ANSWERBAR_FOLLOWS_MAX};
    }
    page_kit.decision.unchecked = ANSWERBAR_COUNT_MAX;
    CHECK(test, answerbar_kit_show(&page_kit, 0));
    CHECK_EQ_U64(test, answerbar_kit_choose(&page_kit, 5, 600), ANSWERBAR_CHOSEN);
    CHECK_EQ_U64(test, answerbar_kit_give(&page_kit, 5, 700), ANSWERBAR_AGAIN);
    CHECK(test, answerbar_page_kit(&page_after, &page_kit));
    CHECK_EQ_U64(test, page_after.surface.comp_count, ANSWERBAR_COMPONENTS + ANSWERBAR_PAGE_OWN);
    CHECK_EQ_U64(test, page_after.surface.prop_count, ANSWERBAR_PROPS + ANSWERBAR_PAGE_OWN);
    CHECK_EQ_U64(test, page_after.surface.data_count, ANSWERBAR_DATA);
    CHECK(test, page_after.surface.text_used <= ANSWERBAR_TEXT);
    CHECK(test, strstr(answerbar_page_full(&page_after), "999 things not checked") != NULL);
}

CTEST_SUITE("answerbar_page", {"the_next_decision_keeps_the_page", t_the_next_decision_keeps_the_page},
            {"a_place_without_an_answer_is_empty", t_a_place_without_an_answer_is_empty},
            {"the_button_names_the_places_to_choose_from", t_the_button_names_the_places_to_choose_from},
            {"what_is_unchecked_stands_only_in_a_yes", t_what_is_unchecked_stands_only_in_a_yes},
            {"every_part_hangs_on_the_page", t_every_part_hangs_on_the_page},
            {"every_answer_has_its_own_button", t_every_answer_has_its_own_button},
            {"a_tap_on_the_page_becomes_the_answer", t_a_tap_on_the_page_becomes_the_answer},
            {"a_grey_button_sends_nothing", t_a_grey_button_sends_nothing}, {"the_largest_bar_fits", t_the_largest_bar_fits})
