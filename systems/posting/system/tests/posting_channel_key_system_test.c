#include <string.h>

#include "ctest/ctest.h"
#include "systems/posting/channels/catalog/channels_catalog.h"
#include "systems/posting/system/tests/posting_approval_kit.h"

enum {
    CHANNEL_KEY_CHANNEL = 1,
    CHANNEL_KEY_DUE = POSTING_BENCH_START_UTC + 50,
    CHANNEL_KEY_NO_SECRET = 6,
    CHANNEL_KEY_TWO_HOURS_S = 7200,
    CHANNEL_KEY_THERE = CHANNELS_STORE_KEY_THERE,
    CHANNEL_KEY_MISSING = CHANNELS_STORE_KEY_MISSING
};

static void channel_key_look(ctest_t *test, uint8_t of_test, uint8_t of_live, uint32_t version) {
    const channels_store_seen seen = {.at_utc = CHANNEL_KEY_DUE, .state = CHANNELS_STORE_OPEN, .held = {of_test, of_live},
                                      .version = {of_test == CHANNEL_KEY_THERE ? version : 0u, of_live == CHANNEL_KEY_THERE ? version : 0u}};
    CHECK_EQ_I64(test, posting_bench_step(approval_kit_bench(), CHANNELS_STORE_SEEN, &seen, sizeof seen), EVSTEP_DONE);
}

static void channel_key_answer(ctest_t *test, uint16_t status, uint8_t outcome, const char *body) {
    const e2e_answer_spec answer = {.status = status, .outcome = outcome, .exchanged = status != 0u ? 1u : 0u, .body = body};
    CHECK_EQ_I64(test, e2e_answer_latest_go(approval_kit_bench(), &answer), EVSTEP_DONE);
    e2e_drain_editorial(approval_kit_bench(), 4u);
}

static void channel_key_due(ctest_t *test) {
    approval_kit_open(test, CHANNEL_KEY_CHANNEL, 0u);
    approval_kit_schedule(test, CHANNEL_KEY_CHANNEL, CHANNEL_KEY_DUE);
    approval_kit_run_to_call(test);
    CHECK_EQ_U64(test, approval_kit_calls(), 1u);
}

static void channel_key_calls(ctest_t *test, uint32_t count) {
    for (uint32_t round = 0; round < 3u; round++) approval_kit_run_to_call(test);
    CHECK_EQ_U64(test, approval_kit_calls(), count);
}

static void channel_key_shows(ctest_t *test, uint8_t tool, const char *words) {
    CHECK(test, approval_kit_tool(test, tool, "{}"));
    CHECK_EQ_STR(test, approval_kit_says(words) ? words : approval_kit_reply(), words);
}

static bool channel_key_alerts(ctest_t *test, const char *words) {
    return approval_kit_tool(test, POSTING_TOOL_ALERTS, "{}") && approval_kit_says(words);
}

static void t_the_key_of_another_channel_promises_and_changes_nothing(ctest_t *test) {
    channel_key_due(test);
    channel_key_look(test, CHANNEL_KEY_MISSING, CHANNEL_KEY_THERE, 1u);
    channel_key_answer(test, 0u, CHANNEL_KEY_NO_SECRET, "");
    channel_key_look(test, CHANNEL_KEY_MISSING, CHANNEL_KEY_THERE, 1u);
    CHECK(test, channel_key_alerts(test, "alerts: 1 ") && !approval_kit_says("by itself"));
    CHECK(test, approval_kit_says("switch the channel on again"));
    channel_key_look(test, CHANNEL_KEY_THERE, CHANNEL_KEY_THERE, 1u);
    CHECK(test, channel_key_alerts(test, "alerts: 1 "));
    channel_key_calls(test, 1u);
}

static void t_a_key_that_is_entered_again_gives_one_try_for_each_version(ctest_t *test) {
    channel_key_due(test);
    channel_key_look(test, CHANNEL_KEY_THERE, CHANNEL_KEY_THERE, 3u);
    channel_key_answer(test, 0u, CHANNEL_KEY_NO_SECRET, "");
    channel_key_look(test, CHANNEL_KEY_THERE, CHANNEL_KEY_THERE, 3u);
    channel_key_calls(test, 1u);
    approval_kit_restart(test);
    channel_key_look(test, CHANNEL_KEY_THERE, CHANNEL_KEY_THERE, 4u);
    CHECK(test, channel_key_alerts(test, "alerts: 0"));
    channel_key_calls(test, 2u);
    channel_key_answer(test, 0u, CHANNEL_KEY_NO_SECRET, "");
    channel_key_look(test, CHANNEL_KEY_THERE, CHANNEL_KEY_THERE, 4u);
    CHECK(test, channel_key_alerts(test, "alerts: 1 "));
    channel_key_calls(test, 2u);
}

static void t_the_words_say_what_goes_out_when_the_key_comes(ctest_t *test) {
    const editorial_missed_limit_set limit = {.limit_s = CHANNEL_KEY_TWO_HOURS_S};
    channel_key_due(test);
    channel_key_look(test, CHANNEL_KEY_THERE, CHANNEL_KEY_MISSING, 1u);
    channel_key_answer(test, 0u, CHANNEL_KEY_NO_SECRET, "");
    channel_key_shows(test, POSTING_TOOL_ALERTS, "goes on by itself and sends at once every post that is not more than 6 h late");
    CHECK(test, approval_kit_says("action=none") && !approval_kit_says("switch_set"));
    channel_key_shows(test, POSTING_TOOL_WAITING,
                      "add the key in the key store: then Simple sends the post by itself, if it is not more than 6 h late by then");
    CHECK(test, !approval_kit_says("switch_set"));
    CHECK_EQ_I64(test, posting_bench_step(approval_kit_bench(), EDITORIAL_MISSED_LIMIT_SET, &limit, sizeof limit), EVSTEP_DONE);
    channel_key_shows(test, POSTING_TOOL_ALERTS, "every post that is not more than 2 h late");
}

static void t_a_channel_switched_off_by_hand_stays_off(ctest_t *test) {
    channel_key_due(test);
    channel_key_look(test, CHANNEL_KEY_THERE, CHANNEL_KEY_MISSING, 1u);
    channel_key_answer(test, 0u, CHANNEL_KEY_NO_SECRET, "");
    CHECK_EQ_I64(test, e2e_set_switch(approval_kit_bench(), CHANNEL_KEY_CHANNEL, 0u), EVSTEP_DONE);
    channel_key_shows(test, POSTING_TOOL_ALERTS, "do=add the key in the key store; the channel stays off until a person switches it on");
    CHECK(test, !approval_kit_says("by itself") && !approval_kit_says("at once"));
    channel_key_shows(test, POSTING_TOOL_WAITING, "add the key in the key store; the channel stays off until a person switches it on. "
                                                  "Then Simple sends the post, if it is not more than 6 h late by then");
    CHECK(test, !approval_kit_says("by itself"));
    channel_key_look(test, CHANNEL_KEY_THERE, CHANNEL_KEY_THERE, 1u);
    channel_key_calls(test, 1u);
    CHECK_EQ_I64(test, e2e_set_switch(approval_kit_bench(), CHANNEL_KEY_CHANNEL, 1u), EVSTEP_DONE);
    channel_key_calls(test, 2u);
}

static void t_a_stop_for_a_refused_key_keeps_its_alert(ctest_t *test) {
    channel_key_due(test);
    channel_key_look(test, CHANNEL_KEY_MISSING, CHANNEL_KEY_MISSING, 0u);
    channel_key_answer(test, 401u, 0u, "{\"ok\":false,\"error_code\":401,\"description\":\"Unauthorized\"}");
    CHECK(test, channel_key_alerts(test, "alerts: 1 ") && approval_kit_says("the key is wrong or has expired"));
    channel_key_look(test, CHANNEL_KEY_THERE, CHANNEL_KEY_THERE, 1u);
    CHECK(test, channel_key_alerts(test, "alerts: 1 ") && approval_kit_says("the key is wrong or has expired"));
    channel_key_calls(test, 1u);
}

static void t_without_the_store_nothing_is_promised(ctest_t *test) {
    channel_key_due(test);
    channel_key_look(test, CHANNEL_KEY_THERE, CHANNEL_KEY_MISSING, 1u);
    channel_key_answer(test, 0u, CHANNEL_KEY_NO_SECRET, "");
    CHECK(test, channel_key_alerts(test, "goes on by itself"));
    approval_kit_restart(test);
    CHECK(test, channel_key_alerts(test, "switch the channel on again") && !approval_kit_says("by itself"));
    CHECK(test, approval_kit_tool(test, POSTING_TOOL_WAITING, "{}") && approval_kit_says("switch_set"));
    channel_key_look(test, CHANNEL_KEY_THERE, CHANNEL_KEY_THERE, 1u);
    CHECK(test, channel_key_alerts(test, "alerts: 0"));
}

CTEST_SUITE("posting_channel_key_system",
            {"the_key_of_another_channel_promises_and_changes_nothing", t_the_key_of_another_channel_promises_and_changes_nothing},
            {"a_key_that_is_entered_again_gives_one_try_for_each_version", t_a_key_that_is_entered_again_gives_one_try_for_each_version},
            {"the_words_say_what_goes_out_when_the_key_comes", t_the_words_say_what_goes_out_when_the_key_comes},
            {"a_channel_switched_off_by_hand_stays_off", t_a_channel_switched_off_by_hand_stays_off},
            {"a_stop_for_a_refused_key_keeps_its_alert", t_a_stop_for_a_refused_key_keeps_its_alert},
            {"without_the_store_nothing_is_promised", t_without_the_store_nothing_is_promised})
