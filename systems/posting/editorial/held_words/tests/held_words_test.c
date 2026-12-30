#include <string.h>

#include "ctest/ctest.h"
#include "systems/posting/editorial/held_words/held_words.h"
#include "systems/posting/editorial/posting_out/posting_out.h"
#include "systems/posting/shared/posting_approval/posting_approval.h"

enum { HELD_BITS = 8192, HELD_COMBINATIONS = 4 * 5 * 4 * HELD_BITS, HELD_ROOM = 1024 };

static held_words_case held_online(void) {
    held_words_case item = {.is_approved = 1};
    item.text.out = POSTING_BOOK_OUT_ONLINE;
    item.text.has_room = 1;
    item.text.can_edit = 1;
    item.text.can_delete = 1;
    return item;
}

static void t_held_words_beside_an_old_post(ctest_t *test) {
    held_words_case item = held_online();
    CHECK_EQ_U64(test, held_words_row_of(&item), HELD_WORDS_CAME);
    item.text.is_change = 1;
    CHECK_EQ_U64(test, held_words_row_of(&item), HELD_WORDS_NOTHING);
    item.text.own = POSTING_OUT_OWN_UNSENT;
    CHECK_EQ_U64(test, held_words_row_of(&item), HELD_WORDS_NOT_ARRIVED);
    item.text.is_change = 0;
    CHECK_EQ_U64(test, held_words_row_of(&item), HELD_WORDS_REFUSED);
    item.text.can_edit = 0;
    CHECK_EQ_U64(test, held_words_row_of(&item), HELD_WORDS_NO_CHANGE);
    item.text.can_delete = 0;
    CHECK_EQ_U64(test, held_words_row_of(&item), HELD_WORDS_NO_WAY);
    item.text.is_place_away = 1;
    CHECK_EQ_U64(test, held_words_row_of(&item), HELD_WORDS_NO_WAY);
    item.text.can_delete = 1;
    CHECK_EQ_U64(test, held_words_row_of(&item), HELD_WORDS_NO_CHANGE);
    item.text.can_edit = 1;
    CHECK_EQ_U64(test, held_words_row_of(&item), HELD_WORDS_AWAY);
    item.event = HELD_WORDS_EVENT_BEGUN;
    CHECK_EQ_U64(test, held_words_row_of(&item), HELD_WORDS_BEGUN);
    item.event = HELD_WORDS_EVENT_CLOSED;
    CHECK_EQ_U64(test, held_words_row_of(&item), HELD_WORDS_NOTHING);
}

static void t_held_words_beside_a_post_of_a_person(ctest_t *test) {
    held_words_case item = held_online();
    item.text.is_by_person = 1;
    item.text.is_change = 1;
    CHECK_EQ_U64(test, held_words_row_of(&item), HELD_WORDS_BY_A_PERSON);
    item.text.is_change = 0;
    CHECK_EQ_U64(test, held_words_row_of(&item), HELD_WORDS_BY_A_PERSON);
    item.event = HELD_WORDS_EVENT_BEGUN;
    CHECK_EQ_U64(test, held_words_row_of(&item), HELD_WORDS_BEGUN);
    CHECK_EQ_STR(test, held_words_step_of(HELD_WORDS_BY_A_PERSON).action, "reject");
}

static void t_held_words_wait_for_a_destination(ctest_t *test) {
    held_words_case item = held_online();
    item.text.is_place_away = 1;
    item.text.is_change = 1;
    CHECK_EQ_U64(test, held_words_row_of(&item), HELD_WORDS_AWAY_WAITS);
    item.text.own = POSTING_OUT_OWN_OPEN;
    CHECK_EQ_U64(test, held_words_row_of(&item), HELD_WORDS_NOTHING);
    CHECK(test, strstr(held_words_step_of(HELD_WORDS_AWAY_WAITS).todo, "by itself") != NULL);
    item.text.own = POSTING_OUT_OWN_UNSENT;
    CHECK_EQ_U64(test, held_words_row_of(&item), HELD_WORDS_AWAY);
    CHECK(test, strstr(held_words_step_of(HELD_WORDS_AWAY).todo, "then call reject, edit and approve") != NULL);
}

static void t_held_words_of_an_unwanted_post(ctest_t *test) {
    held_words_case item = held_online();
    item.text.is_unwanted = 1;
    CHECK_EQ_U64(test, held_words_row_of(&item), HELD_WORDS_NOTHING);
    item.event = HELD_WORDS_EVENT_BEGUN;
    CHECK_EQ_U64(test, held_words_row_of(&item), HELD_WORDS_MUST_GO);
    item.event = HELD_WORDS_EVENT_HIDDEN;
    CHECK_EQ_U64(test, held_words_row_of(&item), HELD_WORDS_MUST_GO);
    CHECK_EQ_STR(test, held_words_step_of(HELD_WORDS_MUST_GO).action, "withdraw");
}

static void t_held_words_when_nothing_is_online(ctest_t *test) {
    held_words_case item = {.is_approved = 1, .may_go_out = 1};
    item.text.has_room = 1;
    CHECK_EQ_U64(test, held_words_row_of(&item), HELD_WORDS_NOTHING);
    item.text.is_held = 1;
    CHECK_EQ_U64(test, held_words_row_of(&item), HELD_WORDS_FREE);
    item.may_go_out = 0;
    CHECK_EQ_U64(test, held_words_row_of(&item), HELD_WORDS_NOTHING);
    item.text.own = POSTING_OUT_OWN_UNSENT;
    CHECK_EQ_U64(test, held_words_row_of(&item), HELD_WORDS_SEND_REFUSED);
    item.text.has_room = 0;
    CHECK_EQ_U64(test, held_words_row_of(&item), HELD_WORDS_NO_ROOM);
    item.event = HELD_WORDS_EVENT_HIDDEN;
    CHECK_EQ_U64(test, held_words_row_of(&item), HELD_WORDS_HIDDEN);
    item.event = HELD_WORDS_EVENT_BEGUN;
    CHECK_EQ_U64(test, held_words_row_of(&item), HELD_WORDS_TOO_LATE);
    item.text.out = POSTING_BOOK_OUT_MAYBE;
    CHECK_EQ_U64(test, held_words_row_of(&item), HELD_WORDS_LOOKS);
    item.is_asked = 1;
    CHECK_EQ_U64(test, held_words_row_of(&item), HELD_WORDS_NOTHING);
}

static void t_held_words_of_a_stale_text(ctest_t *test) {
    held_words_case item = held_online();
    item.text.state = EDITORIAL_POST_STALE_STATE;
    item.stale_why = POSTING_APPROVAL_EVENT_MOVED;
    CHECK_EQ_U64(test, held_words_row_of(&item), HELD_WORDS_NOTHING);
    item.text.can_edit = 0;
    CHECK_EQ_U64(test, held_words_row_of(&item), HELD_WORDS_STALE_CHANGED);
    item.event = HELD_WORDS_EVENT_BEGUN;
    CHECK_EQ_U64(test, held_words_row_of(&item), HELD_WORDS_STALE_BEGUN);
    CHECK(test, strstr(held_words_step_of(HELD_WORDS_STALE_BEGUN).todo, "edit") == NULL);
    item.event = HELD_WORDS_EVENT_CLOSED;
    CHECK_EQ_U64(test, held_words_row_of(&item), HELD_WORDS_NOTHING);
    item.event = HELD_WORDS_EVENT_HIDDEN;
    item.stale_why = POSTING_APPROVAL_EVENT_NOT_PUBLIC;
    CHECK_EQ_U64(test, held_words_row_of(&item), HELD_WORDS_STALE_HIDDEN);
    item.text.out = POSTING_BOOK_OUT_NONE;
    CHECK_EQ_U64(test, held_words_row_of(&item), HELD_WORDS_NOTHING);
    item.event = HELD_WORDS_EVENT_AHEAD;
    CHECK_EQ_U64(test, held_words_row_of(&item), HELD_WORDS_STALE_PUBLIC);
}

static void t_held_words_begun_closes_only_what_cannot_be_changed(ctest_t *test) {
    held_words_case item = held_online();
    item.event = HELD_WORDS_EVENT_BEGUN;
    item.text.is_change = 1;
    item.text.own = POSTING_OUT_OWN_UNSENT;
    CHECK_EQ_U64(test, held_words_row_of(&item), HELD_WORDS_NOT_ARRIVED);
    CHECK(test, strcmp(held_words_step_of(HELD_WORDS_NOT_ARRIVED).action, "edit") == 0);
    item.text.is_place_away = 1;
    CHECK_EQ_U64(test, held_words_row_of(&item), HELD_WORDS_BEGUN);
    item.text.is_place_away = 0;
    item.text.can_edit = 0;
    CHECK_EQ_U64(test, held_words_row_of(&item), HELD_WORDS_BEGUN);
    CHECK(test, strstr(held_words_step_of(HELD_WORDS_STALE_HIDDEN).todo, "publish") == NULL);
}

static uint8_t held_bit(uint32_t number, uint32_t place) {
    return (number >> place) & 1u;
}

static held_words_case held_combination(uint32_t number) {
    const uint32_t bits = number % HELD_BITS;
    const uint32_t rest = number / HELD_BITS;
    held_words_case item = {.event = (held_words_event)(rest % 4u), .is_approved = held_bit(bits, 0), .is_missed = held_bit(bits, 1),
                            .may_go_out = held_bit(bits, 2), .is_asked = held_bit(bits, 10),
                            .stale_why = held_bit(bits, 1) != 0 ? POSTING_APPROVAL_EVENT_NOT_PUBLIC : POSTING_APPROVAL_EVENT_MOVED};
    item.text.state = held_bit(bits, 11) != 0 ? EDITORIAL_POST_STALE_STATE : EDITORIAL_POST_APPROVED_STATE;
    item.text.out = (posting_book_out)(rest / 4u % 4u);
    item.text.own = (posting_out_own)(rest / 16u);
    item.text.is_unwanted = held_bit(bits, 3);
    item.text.is_older_pack = item.text.out == POSTING_BOOK_OUT_MAYBE ? held_bit(bits, 3) : 0u;
    item.text.is_change = held_bit(bits, 4);
    item.text.is_held = held_bit(bits, 5);
    item.text.has_room = held_bit(bits, 6);
    item.text.is_place_away = held_bit(bits, 7);
    item.text.can_edit = held_bit(bits, 8);
    item.text.can_delete = held_bit(bits, 9);
    item.text.is_by_person = held_bit(bits, 12);
    return item;
}

static bool held_names(const held_words_step *step, const char *action) {
    return strcmp(step->action, action) == 0;
}

static bool held_nothing_went(const held_words_case *item) {
    return item->text.own == POSTING_OUT_OWN_NONE || item->text.own == POSTING_OUT_OWN_UNSENT;
}

static bool held_may_reject(const held_words_case *item) {
    return item->text.out == POSTING_BOOK_OUT_ONLINE && item->text.is_unwanted == 0 && held_nothing_went(item);
}

static bool held_may_schedule(const held_words_case *item) {
    return item->text.out == POSTING_BOOK_OUT_NONE && item->may_go_out != 0 && item->text.has_room != 0;
}

static bool held_may_edit(const held_words_case *item) {
    return item->text.out == POSTING_BOOK_OUT_ONLINE && item->text.is_change != 0 && item->text.own == POSTING_OUT_OWN_UNSENT;
}

static bool held_may_withdraw(const held_words_case *item) {
    return item->text.out == POSTING_BOOK_OUT_NONE || item->text.is_unwanted != 0;
}

static bool held_action_fits(const held_words_case *item, const held_words_step *step) {
    if (item->text.state == EDITORIAL_POST_STALE_STATE) return held_names(step, item->text.out == POSTING_BOOK_OUT_NONE ? "edit" : "show");
    if (item->is_approved == 0) return false;
    if (held_names(step, "reject")) return held_may_reject(item);
    if (held_names(step, "schedule")) return held_may_schedule(item);
    if (held_names(step, "edit")) return held_may_edit(item);
    if (held_names(step, "withdraw")) return held_may_withdraw(item);
    return held_names(step, "none") || held_names(step, "show");
}

static bool held_row_fits(const held_words_case *item, held_words_row row) {
    const held_words_step step = held_words_step_of(row);
    if (row == HELD_WORDS_NOTHING) return step.action == NULL && step.reason == NULL && step.todo == NULL;
    if (step.action == NULL || step.reason == NULL || step.todo == NULL) return false;
    return held_action_fits(item, &step);
}

static void t_held_words_every_combination_fits(ctest_t *test) {
    static uint32_t seen[HELD_WORDS_ROWS];
    memset(seen, 0, sizeof seen);
    for (uint32_t number = 0; number < HELD_COMBINATIONS; number++) {
        const held_words_case item = held_combination(number);
        const held_words_row row = held_words_row_of(&item);
        CHECK(test, row < HELD_WORDS_ROWS);
        CHECK(test, held_row_fits(&item, row));
        seen[row] += 1u;
    }
    for (uint32_t row = 0; row < HELD_WORDS_ROWS; row++) CHECK(test, seen[row] > 0);
}

static void t_held_words_say_reason_and_step(ctest_t *test) {
    static char room[HELD_ROOM];
    for (uint32_t row = HELD_WORDS_NOTHING; row < HELD_WORDS_ROWS; row++) {
        posting_view_buf buf = {.data = room, .cap = sizeof room};
        held_words_say(&buf, (held_words_row)row);
        CHECK(test, !buf.overflow);
        CHECK_EQ_U64(test, buf.used > 0, row != HELD_WORDS_NOTHING);
    }
}

CTEST_SUITE("held_words",
            {"beside_an_old_post", t_held_words_beside_an_old_post},
            {"beside_a_post_of_a_person", t_held_words_beside_a_post_of_a_person},
            {"wait_for_a_destination", t_held_words_wait_for_a_destination},
            {"of_an_unwanted_post", t_held_words_of_an_unwanted_post},
            {"of_a_stale_text", t_held_words_of_a_stale_text},
            {"begun_closes_only_what_cannot_be_changed", t_held_words_begun_closes_only_what_cannot_be_changed},
            {"when_nothing_is_online", t_held_words_when_nothing_is_online},
            {"every_combination_fits", t_held_words_every_combination_fits},
            {"say_reason_and_step", t_held_words_say_reason_and_step})
