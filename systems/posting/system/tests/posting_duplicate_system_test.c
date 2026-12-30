#include <stdio.h>
#include <string.h>

#include "ctest/ctest.h"
#include "systems/posting/system/tests/posting_approval_kit.h"

enum { TWICE_PAGE = 4, TWICE_SOON = POSTING_BENCH_START_UTC + 50, TWICE_TURNS = 14, TWICE_TURN_S = 400, TWICE_ROUNDS = 3, TWICE_FINE = 200,
       TWICE_REFUSED = 400, TWICE_AWAY = 503, TWICE_ARGS_BYTES = 200, TWICE_HEX_BYTES = 33,
       TWICE_CAN_BOTH = EDITORIAL_CHAN_CAN_EDIT | EDITORIAL_CHAN_CAN_DELETE };

static const char TWICE_SAME[] = "{\"error\":{\"message\":\"Duplicate status message\",\"code\":506}}";
static const char TWICE_WRONG[] = "{\"error\":{\"message\":\"Invalid parameter\",\"code\":100}}";
static const char TWICE_NOTHING[] = "{\"data\":[]}";
static const char TWICE_FIRST_SEND[] =
    "{\"data\":[{\"id\":\"100000000001_42\",\"message\":\"Come and dance\",\"created_time\":\"2027-01-15T08:17:30+0000\"}]}";
static const char TWICE_BY_HAND[] =
    "{\"data\":[{\"id\":\"100000000001_7\",\"message\":\"Come and dance\",\"created_time\":\"2027-01-15T07:00:00+0000\"}]}";

static void twice_answer(ctest_t *test, uint16_t status, const char *body) {
    const e2e_answer_spec answer = {.status = status, .exchanged = 1u, .body = body};
    CHECK_EQ_I64(test, e2e_answer_latest_go(approval_kit_bench(), &answer), EVSTEP_DONE);
    e2e_drain_editorial(approval_kit_bench(), TWICE_ROUNDS);
}

static uint32_t twice_sends(void) { return e2e_area_count_request_text(approval_kit_bench(), "message="); }

static const publications_record *twice_record(void) { return publications_at(posting_bench_pubs(approval_kit_bench()), 0); }

static core_str_t twice_number(void) { return publications_remote_id(posting_bench_pubs(approval_kit_bench()), twice_record()); }

static void twice_sent(ctest_t *test, uint16_t status, const char *body) {
    approval_kit_open(test, TWICE_PAGE, TWICE_CAN_BOTH);
    approval_kit_schedule(test, TWICE_PAGE, TWICE_SOON);
    approval_kit_run_to_call(test);
    CHECK_EQ_U64(test, twice_sends(), 1u);
    twice_answer(test, status, body);
}

static void twice_passes(ctest_t *test, uint32_t step_s) {
    CHECK_EQ_I64(test, e2e_tick_kind(approval_kit_bench(), EDITORIAL_CLOCK_TICK, 1u), EVSTEP_DONE);
    CHECK_EQ_I64(test, e2e_tick_channels(approval_kit_bench(), step_s), EVSTEP_DONE);
}

static bool twice_is_open(ctest_t *test) {
    CHECK(test, approval_kit_tool(test, POSTING_TOOL_ALERTS, "{}"));
    return twice_record()->state != EDITORIAL_PUB_LIVE_STATE && !approval_kit_says(" action=resolve pub_id=");
}

static uint32_t twice_looks(ctest_t *test, const char *list) {
    uint32_t looks = 0;
    for (uint32_t turn = 0; turn < TWICE_TURNS && twice_is_open(test); turn++) {
        const uint32_t calls = approval_kit_calls();
        twice_passes(test, TWICE_TURN_S);
        if (approval_kit_calls() == calls) continue;
        twice_answer(test, TWICE_FINE, list);
        looks += 1u;
    }
    return looks;
}

static bool twice_resolve(ctest_t *test, const char *more) {
    char args[TWICE_ARGS_BYTES];
    char hex[TWICE_HEX_BYTES];
    for (uint32_t index = 0; index < EDITORIAL_ID_BYTES; index++) {
        (void)snprintf(hex + 2u * index, 3u, "%02x", (unsigned)twice_record()->pub_id[index]);
    }
    (void)snprintf(args, sizeof args, "{\"pub_id\":\"%s\"%s}", hex, more);
    return approval_kit_tool(test, POSTING_TOOL_RESOLVE, args);
}

static void twice_asks_a_person(ctest_t *test) {
    CHECK(test, approval_kit_tool(test, POSTING_TOOL_ALERTS, "{}"));
    CHECK(test, approval_kit_says("alerts: 1 ") && approval_kit_says("the channel gave no clear answer; the post may be online"));
    CHECK(test, approval_kit_says(" action=resolve pub_id=") && !approval_kit_says("schedule it again"));
    (void)twice_resolve(test, "");
    CHECK(test, approval_kit_says("a post that begins \"Come and dance\""));
    CHECK(test, approval_kit_says("also when the same text was posted there earlier or by a person"));
}

static void t_twice_the_first_post_is_found_and_is_live(ctest_t *test) {
    twice_sent(test, TWICE_AWAY, "{}");
    CHECK(test, twice_looks(test, TWICE_NOTHING) > 0u);
    CHECK(test, twice_resolve(test, ",\"outcome\":\"send_again\""));
    for (uint32_t round = 0; round < TWICE_ROUNDS; round++) twice_passes(test, 1u);
    CHECK_EQ_U64(test, twice_sends(), 2u);
    twice_answer(test, TWICE_REFUSED, TWICE_SAME);
    CHECK(test, twice_looks(test, TWICE_FIRST_SEND) > 0u);
    CHECK_EQ_U64(test, twice_record()->state, EDITORIAL_PUB_LIVE_STATE);
    CHECK(test, core_str_eq(twice_number(), core_str_from_cstr("100000000001_42")));
    CHECK(test, approval_kit_tool(test, POSTING_TOOL_ALERTS, "{}") && approval_kit_says("alerts: 0 "));
    CHECK_EQ_U64(test, twice_sends(), 2u);
}

static void t_twice_a_post_by_hand_is_left_to_a_person(ctest_t *test) {
    twice_sent(test, TWICE_REFUSED, TWICE_SAME);
    CHECK(test, twice_looks(test, TWICE_BY_HAND) > 0u);
    CHECK_EQ_U64(test, twice_number().len, 0u);
    twice_asks_a_person(test);
    CHECK(test, twice_resolve(test, ",\"outcome\":\"online\",\"message\":\"100000000001_7\""));
    CHECK_EQ_U64(test, twice_record()->state, EDITORIAL_PUB_LIVE_STATE);
    CHECK_EQ_U64(test, twice_sends(), 1u);
}

static void t_twice_nothing_there_is_left_to_a_person(ctest_t *test) {
    twice_sent(test, TWICE_REFUSED, TWICE_SAME);
    CHECK(test, twice_looks(test, TWICE_NOTHING) > 0u);
    twice_asks_a_person(test);
    CHECK_EQ_U64(test, twice_sends(), 1u);
}

static void t_twice_a_true_refusal_stays_one(ctest_t *test) {
    twice_sent(test, TWICE_REFUSED, TWICE_WRONG);
    CHECK_EQ_U64(test, twice_looks(test, TWICE_FIRST_SEND), 0u);
    CHECK_EQ_U64(test, twice_record()->state, EDITORIAL_PUB_FAILED_STATE);
    CHECK(test, approval_kit_post_tool(test, POSTING_TOOL_SHOW, "") && approval_kit_says("Invalid parameter"));
    CHECK_EQ_U64(test, twice_sends(), 1u);
}

CTEST_SUITE("posting_duplicate",
            {"the_first_post_is_found_and_is_live", t_twice_the_first_post_is_found_and_is_live},
            {"a_post_by_hand_is_left_to_a_person", t_twice_a_post_by_hand_is_left_to_a_person},
            {"nothing_there_is_left_to_a_person", t_twice_nothing_there_is_left_to_a_person},
            {"a_true_refusal_stays_one", t_twice_a_true_refusal_stays_one})
