#include <string.h>

#include "ctest/ctest.h"
#include "systems/posting/system/tests/posting_place_kit.h"

enum { MOVED_CHANNEL = 1, MOVED_DAY_S = 86400 };

static const char MOVED_ONLINE[] =
    "{\"ok\":true,\"result\":{\"message_id\":42,\"chat\":{\"id\":-1009998887776,\"type\":\"channel\"}}}";

static void moved_wait(ctest_t *test) {
    for (uint32_t round = 0; round < 3u; round++) approval_kit_run_to_call(test);
}

static void moved_switch(ctest_t *test, uint8_t is_on) {
    CHECK_EQ_I64(test, e2e_set_switch(approval_kit_bench(), MOVED_CHANNEL, is_on), EVSTEP_DONE);
    moved_wait(test);
}

static void moved_event(ctest_t *test, uint32_t days) {
    approval_kit_event(test, APPROVAL_KIT_START + (int64_t)days * MOVED_DAY_S, 1);
    moved_wait(test);
}

static void moved_live(ctest_t *test) {
    const editorial_route_set rule = place_kit_rule(1, 0);
    approval_kit_open(test, MOVED_CHANNEL, EDITORIAL_CHAN_CAN_EDIT | EDITORIAL_CHAN_CAN_DELETE);
    place_kit_route(test, &rule);
    place_kit_drafting_on(test, 1);
    moved_event(test, 0);
    CHECK(test, place_kit_drafted_approve(test) && place_kit_drafted_schedule(test));
    moved_wait(test);
    approval_kit_answer(test, MOVED_ONLINE);
    moved_wait(test);
    CHECK_EQ_U64(test, approval_kit_calls(), 1);
}

static void moved_correction_waits(ctest_t *test, const char *text) {
    moved_live(test);
    moved_switch(test, 0);
    moved_event(test, 1);
    if (text != NULL) CHECK(test, place_kit_drafted_tool(test, POSTING_TOOL_EDIT, text));
    CHECK(test, place_kit_drafted_approve(test));
    moved_wait(test);
    moved_event(test, 2);
}

static void moved_says(ctest_t *test, uint16_t tool, const char *words) {
    const bool is_done = tool == POSTING_TOOL_ALERTS ? approval_kit_tool(test, tool, "{}") : place_kit_drafted_tool(test, tool, "");
    CHECK(test, is_done);
    CHECK_EQ_STR(test, approval_kit_says(words) ? words : approval_kit_reply(), words);
}

static void t_moved_again_simple_writes_the_new_text(ctest_t *test) {
    moved_correction_waits(test, NULL);
    approval_kit_restart(test);
    moved_switch(test, 1);
    moved_says(test, POSTING_TOOL_SHOW, "state: draft");
    moved_says(test, POSTING_TOOL_SHOW, "17 January");
    moved_says(test, POSTING_TOOL_ALERTS, "a new version is ready: look at it with show, then approve it");
    CHECK_EQ_U64(test, approval_kit_calls(), 1);
    CHECK(test, place_kit_drafted_approve(test));
    moved_wait(test);
    CHECK_EQ_U64(test, approval_kit_calls(), 2);
    CHECK(test, e2e_area_has_request_text(approval_kit_bench(), "/editMessage"));
}

static void t_moved_again_a_text_of_a_person_stays(ctest_t *test) {
    moved_correction_waits(test, ",\"text\":\"Doors open at ten\"");
    moved_switch(test, 1);
    moved_says(test, POSTING_TOOL_SHOW, "state: stale");
    moved_says(test, POSTING_TOOL_SHOW, "Doors open at ten");
    CHECK_EQ_U64(test, approval_kit_calls(), 1);
}

static void t_moved_again_while_the_correction_is_on_its_way(ctest_t *test) {
    moved_live(test);
    moved_event(test, 1);
    CHECK(test, place_kit_drafted_approve(test));
    moved_wait(test);
    CHECK_EQ_U64(test, approval_kit_calls(), 2);
    moved_event(test, 2);
    approval_kit_answer(test, MOVED_ONLINE);
    moved_wait(test);
    moved_says(test, POSTING_TOOL_ALERTS, "reason=awaiting approval ");
    moved_says(test, POSTING_TOOL_SHOW, "state: draft");
    CHECK_EQ_U64(test, approval_kit_calls(), 2);
}

static void t_moved_again_before_the_first_send_a_person_decides(ctest_t *test) {
    const editorial_route_set rule = place_kit_rule(1, 0);
    approval_kit_open(test, MOVED_CHANNEL, 0);
    place_kit_route(test, &rule);
    place_kit_drafting_on(test, 1);
    moved_event(test, 0);
    CHECK(test, place_kit_drafted_approve(test));
    moved_event(test, 1);
    moved_says(test, POSTING_TOOL_SHOW, "state: stale");
    CHECK_EQ_U64(test, approval_kit_calls(), 0);
}

CTEST_SUITE("posting_moved_again",
            {"simple_writes_the_new_text", t_moved_again_simple_writes_the_new_text},
            {"a_text_of_a_person_stays", t_moved_again_a_text_of_a_person_stays},
            {"while_the_correction_is_on_its_way", t_moved_again_while_the_correction_is_on_its_way},
            {"before_the_first_send_a_person_decides", t_moved_again_before_the_first_send_a_person_decides})
