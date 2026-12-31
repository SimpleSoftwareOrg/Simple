#include <stdbool.h>
#include <stdint.h>
#include <string.h>

#include "ctest/ctest.h"
#include "systems/factory_work/run/run_order/src/run_order_glue.h"
#include "systems/factory_work/run/run_order/tests/order_bench.h"

enum { OLD = 100, BUSY = 200, FIVE_MINUTES = 300, SECOND = 1000000, LISTING = 64 };

static const int64_t hour_us = 3600000000;

typedef bool (*movement)(void);

static unsigned char first_out[LISTING];
static uint32_t outs;

static bool sent(uint16_t kind, const void *payload, uint32_t len) {
    return order_bench_step(kind, payload, len) == EVTEST_OK;
}

static uint8_t answered(void) {
    run_answered answer = {.answer = 0};
    uint32_t len = 0;
    const unsigned char *payload = order_bench_sent(RUN_ANSWERED, &len);
    if (payload != NULL && len == sizeof answer) memcpy(&answer, payload, sizeof answer);
    return answer.answer;
}

static uint8_t press(uint8_t verb, uint64_t run_id, uint8_t source) {
    run_asked asked = {.run_id = run_id, .verb = verb, .source = source};
    return order_bench_ask(&asked) == EVTEST_OK ? answered() : 0u;
}

static uint8_t start(uint8_t given, uint32_t issue) {
    run_start_asked asked = {.issue = issue, .given = given, .source = RUN_SOURCE_SCREEN};
    return sent(RUN_START_ASKED, &asked, sizeof asked) ? answered() : 0u;
}

static bool begin(uint8_t older, uint8_t newer) {
    uint8_t phases[] = {older, newer};
    run_limit limit = {.runs = 2};
    return order_bench_open() && order_bench_rows(phases, 2u) && sent(RUN_LIMIT, &limit, sizeof limit);
}

static bool page_opens(void) {
    run_show_part shown = {.run_id = OLD, .parts = 1, .status = RUN_SHOW_WHOLE, .what = RUN_SHOW_PATCH};
    return sent(RUN_SHOW_PART, &shown, sizeof shown);
}

static bool page_closes(void) {
    run_show_asked log = {.what = RUN_SHOW_LOG};
    return page_opens() && sent(RUN_SHOW_ASKED, &log, sizeof log);
}

static bool card_changes(void) {
    run_start_asked asked = {.issue = 9u, .source = RUN_SOURCE_TOOL};
    return sent(RUN_START_ASKED, &asked, sizeof asked);
}

static bool second_run_ends(void) {
    run_brief_failed failed = {.run_id = BUSY, .reason = 1u};
    return sent(RUN_BRIEF_FAILED, &failed, sizeof failed);
}

static bool buttons_change(void) {
    run_patch_failed failed = {.run_id = BUSY, .reason = 1u};
    return sent(RUN_PATCH_FAILED, &failed, sizeof failed);
}

static bool listed(const char *text) {
    static unsigned char payload[sizeof(run_issues_listed) + LISTING];
    run_issues_listed event = {.count = 2, .text_bytes = strlen(text) & UINT32_MAX};
    memcpy(payload, &event, sizeof event);
    memcpy(payload + sizeof event, text, event.text_bytes);
    return sent(RUN_ISSUES_LISTED, payload, sizeof event + event.text_bytes);
}

static bool issues_turn(void) {
    return listed("5\tfive\n6\tsix\n");
}

static uint8_t retry_after(movement moved, uint8_t newer, int64_t wait_us) {
    if (!begin(RUN_PHASE_FAILED, newer) || !moved()) return 0;
    order_bench_every(wait_us);
    return press(RUN_VERB_RETRY, OLD, RUN_SOURCE_SCREEN);
}

static void holds_a_second(ctest_t *test, movement moved, uint8_t newer) {
    CHECK_EQ_U64(test, retry_after(moved, newer, RUN_SCREEN_LOOK_US - 1), RUN_ANSWER_UNREAD);
    CHECK_EQ_U64(test, retry_after(moved, newer, RUN_SCREEN_LOOK_US), RUN_ANSWER_TAKEN);
}

static void t_an_opened_page_holds_a_second(ctest_t *test) {
    holds_a_second(test, page_opens, RUN_PHASE_FAILED);
}

static void t_a_closed_page_holds_a_second(ctest_t *test) {
    holds_a_second(test, page_closes, RUN_PHASE_FAILED);
}

static void t_another_run_on_the_card_holds_a_second(ctest_t *test) {
    holds_a_second(test, card_changes, RUN_PHASE_FAILED);
}

static void t_the_second_run_ending_holds_a_second(ctest_t *test) {
    holds_a_second(test, second_run_ends, RUN_PHASE_PREPARING);
}

static void t_new_buttons_hold_a_second(ctest_t *test) {
    holds_a_second(test, buttons_change, RUN_PHASE_HARVESTING);
}

static void t_a_discard_is_held_as_a_retry_is(ctest_t *test) {
    CHECK(test, begin(RUN_PHASE_FAILED, RUN_PHASE_PREPARING) && second_run_ends());
    order_bench_every(RUN_SCREEN_LOOK_US - 1);
    CHECK_EQ_U64(test, press(RUN_VERB_DISCARD, OLD, RUN_SOURCE_SCREEN), RUN_ANSWER_UNREAD);
    CHECK_EQ_U64(test, press(RUN_VERB_DISCARD, OLD, RUN_SOURCE_SCREEN), RUN_ANSWER_TAKEN);
}

static void t_a_second_press_a_second_later_gets_through(ctest_t *test) {
    CHECK_EQ_U64(test, retry_after(second_run_ends, RUN_PHASE_PREPARING, 1), RUN_ANSWER_UNREAD);
    order_bench_every(RUN_SCREEN_LOOK_US);
    CHECK_EQ_U64(test, press(RUN_VERB_RETRY, OLD, RUN_SOURCE_SCREEN), RUN_ANSWER_TAKEN);
}

static uint8_t again_after(movement moved, int64_t wait_us, uint8_t source) {
    static const char stored[] = "diff";
    static run_ledger_row row;
    run_again_asked asked = {.run_id = OLD, .note_bytes = 1u, .source = source};
    row = (run_ledger_row){.run_id = OLD, .issue = 5u, .phase = RUN_PHASE_READY, .verdict = RUN_PATCH_GOOD, .patch_bytes = sizeof stored};
    memset(row.patch, 'p', sizeof row.patch);
    memset(asked.patch, 'p', sizeof asked.patch);
    if (!begin(RUN_PHASE_FAILED, RUN_PHASE_FAILED) || !order_bench_set_row(0u, &row)) return 0;
    if (!order_bench_store(row.patch, stored, sizeof stored) || !moved()) return 0;
    order_bench_every(wait_us);
    return order_bench_again(&asked, "n", 1u) == EVTEST_OK ? answered() : 0u;
}

static void t_another_try_with_a_note_is_held_as_a_retry_is(ctest_t *test) {
    CHECK_EQ_U64(test, again_after(page_opens, RUN_SCREEN_LOOK_US - 1, RUN_SOURCE_SCREEN), RUN_ANSWER_UNREAD);
    CHECK_EQ_U64(test, again_after(page_opens, RUN_SCREEN_LOOK_US, RUN_SOURCE_SCREEN), RUN_ANSWER_TAKEN);
    CHECK_EQ_U64(test, again_after(page_opens, 1, RUN_SOURCE_TOOL), RUN_ANSWER_TAKEN);
}

static void t_stop_and_the_tools_are_never_held(ctest_t *test) {
    CHECK(test, begin(RUN_PHASE_FAILED, RUN_PHASE_RUNNING) && page_opens());
    order_bench_every(1);
    CHECK_EQ_U64(test, press(RUN_VERB_STOP, BUSY, RUN_SOURCE_SCREEN), RUN_ANSWER_TAKEN);
    CHECK_EQ_U64(test, press(RUN_VERB_RETRY, OLD, RUN_SOURCE_TOOL), RUN_ANSWER_TAKEN);
    CHECK(test, begin(RUN_PHASE_FAILED, RUN_PHASE_FAILED) && page_opens());
    order_bench_every(1);
    CHECK_EQ_U64(test, press(RUN_VERB_DISCARD, OLD, RUN_SOURCE_TOOL), RUN_ANSWER_TAKEN);
}

static uint8_t start_after(uint8_t given, movement moved, int64_t wait_us) {
    if (!begin(RUN_PHASE_FAILED, RUN_PHASE_FAILED) || !moved()) return 0;
    order_bench_every(wait_us);
    return start(given, 8u);
}

static void t_start_in_the_list_is_held_and_start_in_the_form_is_not(ctest_t *test) {
    movement const moves[] = {page_closes, card_changes, issues_turn};
    for (size_t index = 0; index < sizeof moves / sizeof moves[0]; index++) {
        CHECK_EQ_U64(test, start_after(RUN_GIVEN_LISTED, moves[index], RUN_SCREEN_LOOK_US - 1), RUN_ANSWER_UNREAD);
        CHECK_EQ_U64(test, start_after(RUN_GIVEN_LISTED, moves[index], RUN_SCREEN_LOOK_US), RUN_ANSWER_TAKEN);
        CHECK_EQ_U64(test, start_after(0, moves[index], 1), RUN_ANSWER_TAKEN);
    }
}

static void t_a_clock_set_back_holds_nothing(ctest_t *test) {
    movement const moves[] = {page_opens, page_closes, card_changes, issues_turn};
    for (size_t index = 0; index < sizeof moves / sizeof moves[0]; index++) {
        CHECK_EQ_U64(test, retry_after(moves[index], RUN_PHASE_FAILED, -hour_us), RUN_ANSWER_TAKEN);
        CHECK_EQ_U64(test, start_after(RUN_GIVEN_LISTED, moves[index], -hour_us), RUN_ANSWER_TAKEN);
        CHECK(test, begin(RUN_PHASE_FAILED, RUN_PHASE_FAILED) && moves[index]());
        order_bench_every(-hour_us);
        CHECK_EQ_U64(test, press(RUN_VERB_DISCARD, OLD, RUN_SOURCE_SCREEN), RUN_ANSWER_TAKEN);
    }
}

static void t_a_move_after_the_clock_was_set_back_holds_a_second(ctest_t *test) {
    int64_t const waits[] = {RUN_SCREEN_LOOK_US - 1, RUN_SCREEN_LOOK_US};
    uint8_t const wants[] = {RUN_ANSWER_UNREAD, RUN_ANSWER_TAKEN};
    for (size_t index = 0; index < sizeof wants; index++) {
        CHECK(test, begin(RUN_PHASE_FAILED, RUN_PHASE_FAILED) && page_opens());
        order_bench_every(-hour_us);
        CHECK(test, page_opens());
        order_bench_every(waits[index]);
        CHECK_EQ_U64(test, press(RUN_VERB_RETRY, OLD, RUN_SOURCE_SCREEN), wants[index]);
    }
}

static unsigned char *keep_first(ev_out *out, uint16_t kind, uint32_t len) {
    static unsigned char later[sizeof(run_brief_wanted) + LISTING];
    (void)out;
    (void)kind;
    outs++;
    if (outs == 1u) return len <= sizeof first_out ? first_out : NULL;
    return len <= sizeof later ? later : NULL;
}

static void drop_commit(ev_out *out) {
    (void)out;
}

static const ev_out_ops keep_first_out_ops = {.reserve = keep_first, .commit = drop_commit};

static void t_a_start_without_any_state_is_answered(ctest_t *test) {
    run_start_asked asked = {.issue = 8u, .given = RUN_GIVEN_LISTED, .source = RUN_SOURCE_SCREEN};
    ev_view view = {.read_count = 0};
    ev_head head = {.seq = 1u, .time_us = SECOND};
    ev_out out = {.ops = &keep_first_out_ops};
    run_answered answer = {.answer = 0};
    outs = 0;
    run_order_on_start_asked(&view, &head, &asked, &out);
    memcpy(&answer, first_out, sizeof answer);
    CHECK(test, outs > 0u && answer.issue == 8u);
    CHECK_EQ_U64(test, answer.answer, RUN_ANSWER_TAKEN);
}

static void t_the_issue_list_holds_only_its_own_buttons_and_only_when_it_turns(ctest_t *test) {
    CHECK_EQ_U64(test, retry_after(issues_turn, RUN_PHASE_FAILED, 1), RUN_ANSWER_TAKEN);
    CHECK(test, begin(RUN_PHASE_FAILED, RUN_PHASE_FAILED) && listed("5\tfive\n6\tsix\n"));
    order_bench_every(RUN_SCREEN_LOOK_US);
    CHECK(test, listed("5\tFive, renamed\n6\tsix\n"));
    order_bench_every(1);
    CHECK_EQ_U64(test, start(RUN_GIVEN_LISTED, 9u), RUN_ANSWER_TAKEN);
}

static void t_a_run_at_work_holds_nothing(ctest_t *test) {
    run_agent_usage usage = {.run_id = BUSY};
    CHECK(test, begin(RUN_PHASE_FAILED, RUN_PHASE_RUNNING));
    for (uint32_t second = 0; second < FIVE_MINUTES; second++) {
        usage.tokens[0] = second;
        CHECK(test, sent(RUN_AGENT_USAGE, &usage, sizeof usage));
    }
    order_bench_every(1);
    CHECK(test, sent(RUN_AGENT_USAGE, &usage, sizeof usage));
    CHECK_EQ_U64(test, press(RUN_VERB_RETRY, OLD, RUN_SOURCE_SCREEN), RUN_ANSWER_TAKEN);
}

CTEST_SUITE("run_moved",
            {"an_opened_page_holds_a_second", t_an_opened_page_holds_a_second},
            {"a_closed_page_holds_a_second", t_a_closed_page_holds_a_second},
            {"another_run_on_the_card_holds_a_second", t_another_run_on_the_card_holds_a_second},
            {"the_second_run_ending_holds_a_second", t_the_second_run_ending_holds_a_second},
            {"new_buttons_hold_a_second", t_new_buttons_hold_a_second},
            {"a_discard_is_held_as_a_retry_is", t_a_discard_is_held_as_a_retry_is},
            {"a_second_press_a_second_later_gets_through", t_a_second_press_a_second_later_gets_through},
            {"another_try_with_a_note_is_held_as_a_retry_is", t_another_try_with_a_note_is_held_as_a_retry_is},
            {"stop_and_the_tools_are_never_held", t_stop_and_the_tools_are_never_held},
            {"start_in_the_list_is_held_and_start_in_the_form_is_not", t_start_in_the_list_is_held_and_start_in_the_form_is_not},
            {"a_clock_set_back_holds_nothing", t_a_clock_set_back_holds_nothing},
            {"a_move_after_the_clock_was_set_back_holds_a_second", t_a_move_after_the_clock_was_set_back_holds_a_second},
            {"a_start_without_any_state_is_answered", t_a_start_without_any_state_is_answered},
            {"the_issue_list_holds_only_its_own_buttons_and_only_when_it_turns",
             t_the_issue_list_holds_only_its_own_buttons_and_only_when_it_turns},
            {"a_run_at_work_holds_nothing", t_a_run_at_work_holds_nothing})
