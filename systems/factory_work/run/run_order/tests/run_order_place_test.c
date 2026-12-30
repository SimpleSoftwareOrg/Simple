#include <stdbool.h>
#include <stdint.h>
#include <string.h>

#include "ctest/ctest.h"
#include "systems/factory_work/run/run_order/tests/order_bench.h"

enum { FIRST_ISSUE = 576, SECOND_ISSUE = 577, THIRD_ISSUE = 578, OLDER = 100 };

static bool at_once(uint8_t runs) {
    run_limit limit = {.runs = runs};
    return order_bench_step(RUN_LIMIT, &limit, sizeof limit) == EVTEST_OK;
}

static bool two_at_once(void) {
    return at_once(2u);
}

static bool started(uint32_t issue) {
    return order_bench_verb(RUN_VERB_START, 0, issue) == EVTEST_OK;
}

static uint8_t sent_place(void) {
    run_place_set place = {.place = 0};
    run_answered answer = {.run_id = 0};
    uint32_t len = 0;
    const unsigned char *payload = order_bench_sent(RUN_PLACE_SET, &len);
    if (payload == NULL || len != sizeof place || !order_bench_answer(&answer)) return 0;
    memcpy(&place, payload, sizeof place);
    return place.run_id == answer.run_id ? place.place : 0;
}

static uint8_t row_place(uint32_t row) {
    return order_bench_ledger()->rows[row].place;
}

static void t_the_first_start_says_no_place_and_the_second_says_two(ctest_t *test) {
    CHECK(test, order_bench_open() && two_at_once() && started(FIRST_ISSUE));
    CHECK_EQ_U64(test, order_bench_outputs(), 3u);
    CHECK(test, started(SECOND_ISSUE));
    CHECK_EQ_U64(test, order_bench_outputs(), 4u);
    CHECK_EQ_U64(test, order_bench_kind_at(2u), RUN_PLACE_SET);
    CHECK_EQ_U64(test, sent_place(), RUN_PLACE_SECOND);
    CHECK_EQ_U64(test, row_place(0u), 0u);
    CHECK_EQ_U64(test, row_place(1u), RUN_PLACE_SECOND);
}

static void t_four_starts_take_four_places_and_the_fifth_is_busy(ctest_t *test) {
    CHECK(test, order_bench_open() && at_once(4u) && started(FIRST_ISSUE));
    for (uint32_t index = 1; index < 4u; index++) {
        CHECK(test, started(FIRST_ISSUE + index));
        CHECK_EQ_U64(test, sent_place(), index + 1u);
        CHECK_EQ_U64(test, row_place(index), index + 1u);
    }
    CHECK(test, started(FIRST_ISSUE + 4u));
    CHECK_EQ_U64(test, order_bench_outputs(), 1u);
    CHECK(test, order_bench_ledger()->used == 4u);
}

static void t_the_lowest_free_place_is_taken(ctest_t *test) {
    static run_ledger_row rows[4];
    for (uint8_t gone = RUN_PLACE_FIRST; gone <= RUN_PLACE_LAST; gone++) {
        CHECK(test, order_bench_open());
        for (uint8_t place = RUN_PLACE_FIRST; place <= RUN_PLACE_LAST; place++) {
            rows[place - 1u] = (run_ledger_row){.run_id = OLDER + place, .issue = OLDER + place, .place = place,
                                                .phase = place == gone ? RUN_PHASE_READY : RUN_PHASE_RUNNING};
            CHECK(test, order_bench_set_row(place - 1u, &rows[place - 1u]));
        }
        CHECK(test, at_once(4u) && started(FIRST_ISSUE));
        CHECK_EQ_U64(test, sent_place(), gone == RUN_PLACE_FIRST ? 0u : gone);
    }
}

static void t_a_lowered_number_never_gives_a_place_above_it(ctest_t *test) {
    static run_ledger_row fourth;
    fourth = (run_ledger_row){.run_id = OLDER, .issue = OLDER, .phase = RUN_PHASE_RUNNING, .place = RUN_PLACE_LAST};
    CHECK(test, order_bench_open() && order_bench_set_row(0u, &fourth));
    CHECK(test, two_at_once() && started(FIRST_ISSUE));
    CHECK_EQ_U64(test, order_bench_outputs(), 3u);
    CHECK(test, started(SECOND_ISSUE));
    CHECK_EQ_U64(test, order_bench_outputs(), 1u);
}

static bool beside(uint8_t phase, uint8_t place) {
    static run_ledger_row row;
    row = (run_ledger_row){.run_id = OLDER, .issue = FIRST_ISSUE, .phase = phase, .place = place};
    return order_bench_open() && order_bench_set_row(0u, &row) && two_at_once() && started(SECOND_ISSUE);
}

static void t_a_working_run_holds_its_place_until_its_patch_is_in(ctest_t *test) {
    static const uint8_t phases[] = {RUN_PHASE_PREPARING, RUN_PHASE_RUNNING, RUN_PHASE_HARVESTING};
    for (uint32_t index = 0; index < sizeof phases / sizeof phases[0]; index++) {
        CHECK(test, beside(phases[index], 0u));
        CHECK_EQ_U64(test, sent_place(), RUN_PLACE_SECOND);
    }
}

static void t_place_one_is_taken_when_it_is_free(ctest_t *test) {
    CHECK(test, beside(RUN_PHASE_RUNNING, RUN_PLACE_SECOND));
    CHECK_EQ_U64(test, order_bench_outputs(), 3u);
    CHECK(test, beside(RUN_PHASE_READY, 0u));
    CHECK_EQ_U64(test, order_bench_outputs(), 3u);
}

static void t_a_retry_beside_a_working_run_gets_place_two(ctest_t *test) {
    static run_ledger_row failed;
    static run_ledger_row working;
    failed = (run_ledger_row){.run_id = OLDER, .issue = FIRST_ISSUE, .phase = RUN_PHASE_FAILED};
    working = (run_ledger_row){.run_id = OLDER + OLDER, .issue = SECOND_ISSUE, .phase = RUN_PHASE_RUNNING};
    CHECK(test, order_bench_open() && order_bench_set_row(0u, &failed) && order_bench_set_row(1u, &working) && two_at_once());
    CHECK_EQ_I64(test, order_bench_verb(RUN_VERB_RETRY, OLDER, 0), EVTEST_OK);
    CHECK_EQ_U64(test, sent_place(), RUN_PLACE_SECOND);
    CHECK_EQ_U64(test, row_place(2u), RUN_PLACE_SECOND);
}

static const char patch_data[] = "diff --1\n";

static bool followed_beside(void) {
    static run_ledger_row ready;
    static run_ledger_row working;
    run_again_asked asked = {.call_seq = ORDER_BENCH_CALL, .run_id = OLDER, .note_bytes = 1u, .source = RUN_SOURCE_TOOL};
    ready = (run_ledger_row){.run_id = OLDER, .issue = FIRST_ISSUE, .phase = RUN_PHASE_READY, .verdict = RUN_PATCH_GOOD,
                             .patch_bytes = sizeof patch_data - 1u};
    working = (run_ledger_row){.run_id = OLDER + OLDER, .issue = SECOND_ISSUE, .phase = RUN_PHASE_RUNNING};
    memset(ready.patch, 'p', sizeof ready.patch);
    memset(asked.patch, 'p', sizeof asked.patch);
    return order_bench_open() && order_bench_set_row(0u, &ready) && order_bench_set_row(1u, &working) && two_at_once() &&
           order_bench_store(ready.patch, patch_data, sizeof patch_data - 1u) && order_bench_again(&asked, "n", 1u) == EVTEST_OK;
}

static void t_a_follow_up_beside_a_working_run_gets_place_two(ctest_t *test) {
    CHECK(test, followed_beside());
    CHECK_EQ_U64(test, sent_place(), RUN_PLACE_SECOND);
    CHECK_EQ_U64(test, row_place(2u), RUN_PLACE_SECOND);
}

static void t_a_third_start_is_busy_and_says_no_place(ctest_t *test) {
    CHECK(test, order_bench_open() && two_at_once() && started(FIRST_ISSUE) && started(SECOND_ISSUE));
    CHECK(test, started(THIRD_ISSUE));
    CHECK_EQ_U64(test, order_bench_outputs(), 1u);
}

static uint8_t pressed(uint8_t verb) {
    run_asked asked = {.run_id = OLDER, .call_seq = ORDER_BENCH_CALL, .verb = verb, .source = RUN_SOURCE_SCREEN};
    run_answered answer = {.answer = 0};
    uint32_t len = 0;
    const unsigned char *payload = order_bench_ask(&asked) == EVTEST_OK ? order_bench_sent(RUN_ANSWERED, &len) : NULL;
    if (payload != NULL && len == sizeof answer) memcpy(&answer, payload, sizeof answer);
    return answer.answer;
}

static void t_the_log_page_is_no_look_at_the_patch(ctest_t *test) {
    static run_ledger_row ready;
    ready = (run_ledger_row){.run_id = OLDER, .issue = FIRST_ISSUE, .phase = RUN_PHASE_READY, .verdict = RUN_PATCH_GOOD,
                             .patch_bytes = sizeof patch_data - 1u};
    memset(ready.patch, 'p', sizeof ready.patch);
    CHECK(test, order_bench_open() && order_bench_set_row(0u, &ready) && order_bench_opened(0u, 1u, 1u));
    CHECK(test, order_bench_turned(RUN_SHOW_LOG));
    CHECK_EQ_U64(test, pressed(RUN_VERB_PUBLISH), RUN_ANSWER_UNREAD);
    CHECK_EQ_U64(test, pressed(RUN_VERB_DISCARD), RUN_ANSWER_UNREAD);
    CHECK_EQ_U64(test, order_bench_ledger()->rows[0].phase, RUN_PHASE_READY);
    CHECK(test, order_bench_turned(RUN_SHOW_PATCH));
    CHECK_EQ_U64(test, pressed(RUN_VERB_PUBLISH), RUN_ANSWER_TAKEN);
}

static void stop_comes_late(ctest_t *test, uint8_t phase) {
    static run_ledger_row ended;
    static run_ledger_row working;
    uint32_t len = 0;
    ended = (run_ledger_row){.run_id = OLDER, .issue = FIRST_ISSUE, .phase = phase, .beside = 1u};
    working = (run_ledger_row){.run_id = OLDER + OLDER, .issue = SECOND_ISSUE, .phase = RUN_PHASE_RUNNING};
    CHECK(test, order_bench_open() && order_bench_set_row(0u, &ended) && order_bench_set_row(1u, &working) && two_at_once());
    CHECK_EQ_U64(test, pressed(RUN_VERB_STOP), RUN_ANSWER_WRONG_STATE);
    CHECK(test, order_bench_sent(RUN_CONTAINER_STOP, &len) == NULL);
    CHECK_EQ_U64(test, order_bench_outputs(), 1u);
    CHECK_EQ_U64(test, order_bench_ledger()->rows[0].halt, RUN_HALT_NONE);
    CHECK_EQ_U64(test, order_bench_ledger()->rows[1].halt, RUN_HALT_NONE);
}

static void t_a_stop_after_the_end_is_answered_and_stops_nothing(ctest_t *test) {
    for (uint8_t phase = RUN_PHASE_HARVESTING; phase <= RUN_PHASE_DISCARDED; phase++) stop_comes_late(test, phase);
}

CTEST_SUITE("run_order_place",
            {"four_starts_take_four_places_and_the_fifth_is_busy", t_four_starts_take_four_places_and_the_fifth_is_busy},
            {"the_lowest_free_place_is_taken", t_the_lowest_free_place_is_taken},
            {"a_lowered_number_never_gives_a_place_above_it", t_a_lowered_number_never_gives_a_place_above_it},
            {"a_stop_after_the_end_is_answered_and_stops_nothing", t_a_stop_after_the_end_is_answered_and_stops_nothing},
            {"the_log_page_is_no_look_at_the_patch", t_the_log_page_is_no_look_at_the_patch},
            {"the_first_start_says_no_place_and_the_second_says_two", t_the_first_start_says_no_place_and_the_second_says_two},
            {"a_working_run_holds_its_place_until_its_patch_is_in", t_a_working_run_holds_its_place_until_its_patch_is_in},
            {"place_one_is_taken_when_it_is_free", t_place_one_is_taken_when_it_is_free},
            {"a_retry_beside_a_working_run_gets_place_two", t_a_retry_beside_a_working_run_gets_place_two},
            {"a_follow_up_beside_a_working_run_gets_place_two", t_a_follow_up_beside_a_working_run_gets_place_two},
            {"a_third_start_is_busy_and_says_no_place", t_a_third_start_is_busy_and_says_no_place})
