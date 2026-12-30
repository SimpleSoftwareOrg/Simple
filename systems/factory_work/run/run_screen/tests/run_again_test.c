#include <stdbool.h>
#include <stdint.h>
#include <string.h>

#include "ctest/ctest.h"
#include "systems/factory_work/run/run_screen/tests/screen_bench.h"

enum { RUN = 1000 };

static bool asks(uint8_t source) {
    run_again_asked asked = {.run_id = RUN, .note_bytes = 1u, .source = source};
    unsigned char payload[RUN_AGAIN_ASKED_BYTES + 1u];
    memcpy(payload, &asked, sizeof asked);
    payload[sizeof asked] = 'n';
    return screen_bench_step(RUN_AGAIN_ASKED, payload, sizeof payload) == EVTEST_OK;
}

static bool answers(uint8_t verb, uint8_t source, uint8_t answer) {
    run_answered event = {.run_id = RUN, .issue = SCREEN_BENCH_ISSUE, .verb = verb, .source = source, .answer = answer};
    return screen_bench_reply(&event) == EVTEST_OK;
}

static bool stands(uint8_t again, uint8_t verb, uint8_t answer) {
    const run_view *view = screen_bench_view();
    return view->again == again && view->verb == verb && view->answer == answer && screen_bench_refold() == EVTEST_OK;
}

static bool opens(void) {
    return screen_bench_open() && screen_bench_run(RUN) == EVTEST_OK;
}

static void t_the_answer_to_again_is_known_as_such(ctest_t *test) {
    CHECK(test, opens() && asks(RUN_SOURCE_SCREEN));
    CHECK(test, stands(RUN_SCREEN_AGAIN_ASKED, RUN_VERB_START, 0u));
    CHECK(test, answers(RUN_VERB_RETRY, RUN_SOURCE_SCREEN, RUN_ANSWER_TRIES));
    CHECK(test, stands(RUN_SCREEN_AGAIN_ANSWERED, RUN_VERB_RETRY, RUN_ANSWER_TRIES));
    CHECK_EQ_U64(test, screen_bench_view()->again_run, RUN);
}

static void t_a_refused_retry_after_it_is_a_retry(ctest_t *test) {
    CHECK(test, opens() && asks(RUN_SOURCE_SCREEN) && answers(RUN_VERB_RETRY, RUN_SOURCE_SCREEN, RUN_ANSWER_UNREAD));
    CHECK(test, answers(RUN_VERB_RETRY, RUN_SOURCE_SCREEN, RUN_ANSWER_UNREAD));
    CHECK(test, stands(RUN_SCREEN_AGAIN_NONE, RUN_VERB_RETRY, RUN_ANSWER_UNREAD));
}

static void t_a_publish_pressed_just_before_keeps_the_mark(ctest_t *test) {
    CHECK(test, opens() && asks(RUN_SOURCE_SCREEN) && answers(RUN_VERB_PUBLISH, RUN_SOURCE_SCREEN, RUN_ANSWER_UNREAD));
    CHECK(test, stands(RUN_SCREEN_AGAIN_ASKED, RUN_VERB_PUBLISH, RUN_ANSWER_UNREAD));
    CHECK(test, answers(RUN_VERB_RETRY, RUN_SOURCE_SCREEN, RUN_ANSWER_BUSY));
    CHECK(test, stands(RUN_SCREEN_AGAIN_ANSWERED, RUN_VERB_RETRY, RUN_ANSWER_BUSY));
}

static void t_a_publish_pressed_just_after_has_its_own_answer(ctest_t *test) {
    CHECK(test, opens() && asks(RUN_SOURCE_SCREEN) && answers(RUN_VERB_RETRY, RUN_SOURCE_SCREEN, RUN_ANSWER_GONE));
    CHECK(test, answers(RUN_VERB_PUBLISH, RUN_SOURCE_SCREEN, RUN_ANSWER_UNREAD));
    CHECK(test, stands(RUN_SCREEN_AGAIN_NONE, RUN_VERB_PUBLISH, RUN_ANSWER_UNREAD));
}

static void t_the_tool_leaves_the_screen_alone(ctest_t *test) {
    CHECK(test, opens() && asks(RUN_SOURCE_TOOL));
    CHECK(test, stands(RUN_SCREEN_AGAIN_NONE, RUN_VERB_START, 0u));
    CHECK(test, asks(RUN_SOURCE_SCREEN) && answers(RUN_VERB_RETRY, RUN_SOURCE_TOOL, RUN_ANSWER_TRIES));
    CHECK(test, stands(RUN_SCREEN_AGAIN_ASKED, RUN_VERB_START, 0u));
}

static void t_a_plain_retry_keeps_the_run_it_was_pressed_on(ctest_t *test) {
    run_asked asked = {.run_id = RUN, .verb = RUN_VERB_RETRY, .source = RUN_SOURCE_TOOL};
    CHECK(test, opens() && screen_bench_step(RUN_ASKED, &asked, sizeof asked) == EVTEST_OK);
    CHECK_EQ_U64(test, screen_bench_view()->again_run, 0u);
    asked.source = RUN_SOURCE_SCREEN;
    asked.verb = RUN_VERB_DISCARD;
    CHECK(test, screen_bench_step(RUN_ASKED, &asked, sizeof asked) == EVTEST_OK);
    CHECK_EQ_U64(test, screen_bench_view()->again_run, 0u);
    asked.verb = RUN_VERB_RETRY;
    CHECK(test, screen_bench_step(RUN_ASKED, &asked, sizeof asked) == EVTEST_OK);
    CHECK_EQ_U64(test, screen_bench_view()->again_run, RUN);
    CHECK_EQ_U64(test, screen_bench_view()->again, RUN_SCREEN_AGAIN_NONE);
    asked.run_id = RUN + 1u;
    CHECK(test, asks(RUN_SOURCE_SCREEN) && screen_bench_step(RUN_ASKED, &asked, sizeof asked) == EVTEST_OK);
    CHECK_EQ_U64(test, screen_bench_view()->again_run, RUN);
}

static void t_a_restart_forgets_an_open_ask_and_keeps_an_answer(ctest_t *test) {
    CHECK(test, opens() && asks(RUN_SOURCE_SCREEN) && screen_bench_restart() == EVTEST_OK);
    CHECK_EQ_U64(test, screen_bench_view()->again, RUN_SCREEN_AGAIN_NONE);
    CHECK(test, asks(RUN_SOURCE_SCREEN) && answers(RUN_VERB_RETRY, RUN_SOURCE_SCREEN, RUN_ANSWER_GONE));
    CHECK(test, screen_bench_restart() == EVTEST_OK && stands(RUN_SCREEN_AGAIN_ANSWERED, RUN_VERB_RETRY, RUN_ANSWER_GONE));
}

CTEST_SUITE("run_again",
            {"the_answer_to_again_is_known_as_such", t_the_answer_to_again_is_known_as_such},
            {"a_refused_retry_after_it_is_a_retry", t_a_refused_retry_after_it_is_a_retry},
            {"a_publish_pressed_just_before_keeps_the_mark", t_a_publish_pressed_just_before_keeps_the_mark},
            {"a_publish_pressed_just_after_has_its_own_answer", t_a_publish_pressed_just_after_has_its_own_answer},
            {"the_tool_leaves_the_screen_alone", t_the_tool_leaves_the_screen_alone},
            {"a_plain_retry_keeps_the_run_it_was_pressed_on", t_a_plain_retry_keeps_the_run_it_was_pressed_on},
            {"a_restart_forgets_an_open_ask_and_keeps_an_answer", t_a_restart_forgets_an_open_ask_and_keeps_an_answer})
