#include "ctest/ctest.h"

#include <string.h>

#include "systems/posting/editorial/stand_words/stand_words.h"

static post_step_facts stand_words_facts(uint8_t text, uint8_t place) {
    post_step_facts facts = {{1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1}};
    facts.value[POST_STEP_MESSAGE] = POST_STEP_MESSAGE_ONLINE;
    facts.value[POST_STEP_TEXT] = text;
    facts.value[POST_STEP_PLACE] = place;
    return facts;
}

static void t_stand_words_every_row_says_what_to_do(ctest_t *test) {
    size_t count = 0;
    const stand_words_step *rows = stand_words_rows(&count);
    for (size_t index = 0; index < count; index++) {
        CHECK(test, rows[index].row != POST_STEP_ROW_NONE && rows[index].row < POST_STEP_ROWS);
        CHECK(test, rows[index].action != NULL && rows[index].todo != NULL);
        CHECK(test, strstr(rows[index].todo, "by hand and call withdraw") == NULL);
        CHECK(test, strcmp(rows[index].action, "show") == 0 || strstr(rows[index].todo, rows[index].action) != NULL);
    }
}

static void t_stand_words_a_draft_beside_another_place(ctest_t *test) {
    const post_step_facts moved = stand_words_facts(POST_STEP_TEXT_DRAFT, POST_STEP_PLACE_MOVED);
    const post_step_facts none = stand_words_facts(POST_STEP_TEXT_DRAFT, POST_STEP_PLACE_NONE);
    CHECK_EQ_STR(test, stand_words_of(&moved)->action, "reject");
    CHECK_EQ_STR(test, stand_words_of(&none)->action, "reject");
    CHECK(test, strstr(stand_words_why(&moved), "has another destination") != NULL);
    CHECK(test, strstr(stand_words_why(&none), "has no destination any more") != NULL);
}

static void t_stand_words_a_stale_text_stays(ctest_t *test) {
    const post_step_facts moved = stand_words_facts(POST_STEP_TEXT_STALE, POST_STEP_PLACE_MOVED);
    CHECK_EQ_STR(test, stand_words_of(&moved)->action, "show");
    CHECK(test, stand_words_by_hand(stand_words_of(&moved)));
}

static void t_stand_words_a_refused_change(ctest_t *test) {
    post_step_facts facts = stand_words_facts(POST_STEP_TEXT_STALE, POST_STEP_PLACE_NONE);
    facts.value[POST_STEP_RECORD] = POST_STEP_RECORD_REFUSED;
    CHECK_EQ_STR(test, stand_words_of(&facts)->action, "resolve");
    CHECK(test, strstr(stand_words_of(&facts)->todo, "withdraw") == NULL);
    facts.value[POST_STEP_PLACE] = POST_STEP_PLACE_SAME;
    facts.value[POST_STEP_CAN_EDIT] = POST_STEP_NO;
    CHECK(test, strstr(stand_words_of(&facts)->todo, "call withdraw to take it down") != NULL);
    facts.value[POST_STEP_CAN_DELETE] = POST_STEP_NO;
    CHECK(test, strstr(stand_words_of(&facts)->todo, "call withdraw and do what its answer says") != NULL);
    CHECK(test, stand_words_why(&facts) == NULL);
}

static void t_stand_words_a_refused_change_after_the_event(ctest_t *test) {
    post_step_facts facts = stand_words_facts(POST_STEP_TEXT_APPROVED, POST_STEP_PLACE_SAME);
    facts.value[POST_STEP_RECORD] = POST_STEP_RECORD_REFUSED;
    facts.value[POST_STEP_EVENT] = POST_STEP_EVENT_COMPLETED;
    CHECK_EQ_STR(test, stand_words_of(&facts)->action, "resolve");
    CHECK(test, strstr(stand_words_of(&facts)->todo, "schedule") == NULL);
    facts.value[POST_STEP_EVENT] = POST_STEP_EVENT_OVER;
    CHECK(test, stand_words_of(&facts) == NULL);
}

static void t_stand_words_a_number_typed_by_hand(ctest_t *test) {
    post_step_facts facts = stand_words_facts(POST_STEP_TEXT_DRAFT, POST_STEP_PLACE_SAME);
    facts.value[POST_STEP_NUMBER] = POST_STEP_NUMBER_TYPED;
    CHECK_EQ_U64(test, post_step_of(&facts)->number, POST_STEP_ROW_APPROVE_CHANGE);
    CHECK_EQ_STR(test, stand_words_of(&facts)->action, "approve");
    CHECK(test, strstr(stand_words_of(&facts)->todo, "Simple does not change the old post") != NULL && stand_words_by_hand(stand_words_of(&facts)));
    facts.value[POST_STEP_TEXT] = POST_STEP_TEXT_OUTDATED;
    CHECK_EQ_U64(test, post_step_of(&facts)->number, POST_STEP_ROW_NEW_VERSION);
    facts.value[POST_STEP_EVENT] = POST_STEP_EVENT_BEGUN;
    CHECK_EQ_STR(test, stand_words_of(&facts)->action, "show");
    CHECK(test, strstr(stand_words_of(&facts)->todo, "edit") == NULL && stand_words_by_hand(stand_words_of(&facts)));
}

static void t_stand_words_another_place_without_the_right_to_change(ctest_t *test) {
    post_step_facts facts = stand_words_facts(POST_STEP_TEXT_DRAFT, POST_STEP_PLACE_MOVED);
    facts.value[POST_STEP_CAN_EDIT] = POST_STEP_NO;
    CHECK(test, strstr(stand_words_of(&facts)->todo, "route_ids_set") == NULL);
    CHECK(test, strstr(stand_words_why(&facts), "cannot change a post that is online") != NULL);
}

static void t_stand_words_why_simple_cannot_change_it(ctest_t *test) {
    post_step_facts facts = stand_words_facts(POST_STEP_TEXT_DRAFT, POST_STEP_PLACE_SAME);
    CHECK_EQ_STR(test, stand_words_of(&facts)->action, "approve");
    CHECK(test, strstr(stand_words_of(&facts)->todo, "or call withdraw to take the old post down") != NULL);
    facts.value[POST_STEP_CAN_DELETE] = POST_STEP_NO;
    CHECK(test, strstr(stand_words_of(&facts)->todo, "call withdraw, delete it there by hand") != NULL);
    facts.value[POST_STEP_CAN_EDIT] = POST_STEP_NO;
    CHECK(test, strstr(stand_words_why(&facts), "cannot change a post that is online") != NULL);
    CHECK(test, strstr(stand_words_of(&facts)->todo, "schedule") != NULL);
    facts.value[POST_STEP_EVENT] = POST_STEP_EVENT_COMPLETED;
    CHECK_EQ_STR(test, stand_words_of(&facts)->action, "reject");
    CHECK(test, strstr(stand_words_of(&facts)->todo, "schedule") == NULL);
}

static void t_stand_words_an_approved_text_that_cannot_go_out(ctest_t *test) {
    static const uint8_t PLACES[] = {POST_STEP_PLACE_MOVED, POST_STEP_PLACE_NONE, POST_STEP_PLACE_SAME};
    static const uint8_t EVENTS[] = {POST_STEP_EVENT_HIDDEN, POST_STEP_EVENT_COMPLETED};
    for (size_t index = 0; index < 6u; index++) {
        post_step_facts facts = stand_words_facts(POST_STEP_TEXT_APPROVED, PLACES[index % 3u]);
        facts.value[POST_STEP_CAN_EDIT] = POST_STEP_NO;
        facts.value[POST_STEP_EVENT] = EVENTS[index / 3u];
        CHECK_EQ_STR(test, stand_words_of(&facts)->action, "reject");
        CHECK(test, strstr(stand_words_of(&facts)->todo, "schedule") == NULL && strstr(stand_words_of(&facts)->todo, "withdraw") == NULL);
        facts.value[POST_STEP_EVENT] = POST_STEP_EVENT_AHEAD;
        CHECK(test, stand_words_of(&facts) == NULL);
    }
}

static void t_stand_words_promises_an_end_only_when_there_is_one(ctest_t *test) {
    static const char END[] = "this notice stays until the event is over";
    post_step_facts facts = stand_words_facts(POST_STEP_TEXT_OUTDATED, POST_STEP_PLACE_MOVED);
    CHECK_EQ_U64(test, post_step_of(&facts)->number, POST_STEP_ROW_PLACE_MOVED_STAYS);
    CHECK(test, strstr(stand_words_of(&facts)->todo, END) != NULL);
    facts.value[POST_STEP_EVENT] = POST_STEP_EVENT_HIDDEN;
    CHECK(test, stand_words_of(&facts) == NULL);
    facts.value[POST_STEP_EVENT] = POST_STEP_EVENT_OVER;
    CHECK(test, stand_words_of(&facts) == NULL);
}

static void t_stand_words_a_week_that_changed(ctest_t *test) {
    post_step_facts facts = stand_words_facts(POST_STEP_TEXT_CURRENT, POST_STEP_PLACE_SAME);
    CHECK(test, stand_words_of_week(&facts) == NULL);
    facts.value[POST_STEP_CAN_EDIT] = POST_STEP_NO;
    CHECK(test, strstr(stand_words_of_week(&facts)->todo, "correct it there by hand; this row ends with its week") != NULL);
    facts.value[POST_STEP_CAN_EDIT] = POST_STEP_YES;
    facts.value[POST_STEP_PLACE] = POST_STEP_PLACE_MOVED;
    CHECK(test, strstr(stand_words_of_week(&facts)->todo, "route_ids_set") != NULL);
    CHECK(test, strstr(stand_words_of_week(&facts)->todo, "until the event is over") == NULL);
}

static void t_stand_words_a_week_that_changed_beside_a_waiting_change(ctest_t *test) {
    post_step_facts facts = stand_words_facts(POST_STEP_TEXT_APPROVED, POST_STEP_PLACE_SAME);
    facts.value[POST_STEP_RECORD] = POST_STEP_RECORD_WAITS;
    CHECK(test, stand_words_of_week(&facts) == NULL);
    facts.value[POST_STEP_CAN_EDIT] = POST_STEP_NO;
    CHECK(test, strstr(stand_words_of_week(&facts)->todo, "correct it there by hand; this row ends with its week") != NULL);
    facts.value[POST_STEP_CAN_EDIT] = POST_STEP_YES;
    facts.value[POST_STEP_NUMBER] = POST_STEP_NUMBER_TYPED;
    CHECK(test, strstr(stand_words_of_week(&facts)->todo, "correct it there by hand; this row ends with its week") != NULL);
    facts.value[POST_STEP_NUMBER] = POST_STEP_NUMBER_KNOWN;
    facts.value[POST_STEP_RECORD] = POST_STEP_RECORD_LOST;
    CHECK(test, strstr(stand_words_of_week(&facts)->todo, "first settle the last change of this post") != NULL);
}

static void t_stand_words_the_rest_has_words_elsewhere(ctest_t *test) {
    const post_step_facts facts = stand_words_facts(POST_STEP_TEXT_CURRENT, POST_STEP_PLACE_SAME);
    CHECK(test, stand_words_of(&facts) == NULL);
}

CTEST_SUITE("stand_words", {"every_row_says_what_to_do", t_stand_words_every_row_says_what_to_do},
            {"a_draft_beside_another_place", t_stand_words_a_draft_beside_another_place},
            {"a_stale_text_stays", t_stand_words_a_stale_text_stays}, {"a_refused_change", t_stand_words_a_refused_change},
            {"a_refused_change_after_the_event", t_stand_words_a_refused_change_after_the_event},
            {"a_number_typed_by_hand", t_stand_words_a_number_typed_by_hand},
            {"another_place_without_the_right_to_change", t_stand_words_another_place_without_the_right_to_change},
            {"why_simple_cannot_change_it", t_stand_words_why_simple_cannot_change_it},
            {"an_approved_text_that_cannot_go_out", t_stand_words_an_approved_text_that_cannot_go_out},
            {"promises_an_end_only_when_there_is_one", t_stand_words_promises_an_end_only_when_there_is_one},
            {"a_week_that_changed", t_stand_words_a_week_that_changed},
            {"a_week_that_changed_beside_a_waiting_change", t_stand_words_a_week_that_changed_beside_a_waiting_change},
            {"the_rest_has_words_elsewhere", t_stand_words_the_rest_has_words_elsewhere})
