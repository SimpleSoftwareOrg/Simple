#include <string.h>

#include "ctest/ctest.h"
#include "systems/posting/channels/catalog/channels_catalog.h"
#include "systems/posting/system/tests/posting_approval_kit.h"

enum { WAITS_CHANNEL = 1, WAITS_DUE = POSTING_BENCH_START_UTC + 50, DRIVER_NO_SECRET = 6, DRIVER_LOCKED = 12, DRIVER_AWAY = 13, DAY_S = 86400 };

static const char ONLINE[] = "{\"ok\":true,\"result\":{\"message_id\":42,\"chat\":{\"id\":-1009998887776,\"type\":\"channel\"}}}";

static void waits_store(ctest_t *test, uint8_t state, uint32_t version) {
    channels_store_seen seen = {.at_utc = WAITS_DUE, .state = state};
    if (state == CHANNELS_STORE_OPEN) seen.held[0] = seen.held[1] = CHANNELS_STORE_KEY_THERE;
    seen.version[0] = version;
    CHECK_EQ_I64(test, posting_bench_step(approval_kit_bench(), CHANNELS_STORE_SEEN, &seen, sizeof seen), EVSTEP_DONE);
}

static void waits_store_opens(ctest_t *test, uint32_t version) {
    waits_store(test, CHANNELS_STORE_OPEN, version);
    CHECK(test, approval_kit_tool(test, POSTING_TOOL_WAITING, "{}") && !approval_kit_says("the key store"));
}

static void waits_driver(ctest_t *test, uint8_t outcome) {
    const e2e_answer_spec answer = {.outcome = outcome, .body = ""};
    CHECK_EQ_I64(test, e2e_answer_latest_go(approval_kit_bench(), &answer), EVSTEP_DONE);
    e2e_drain_editorial(approval_kit_bench(), 4u);
}

static void waits_due(ctest_t *test) {
    approval_kit_open(test, WAITS_CHANNEL, 0u);
    approval_kit_schedule(test, WAITS_CHANNEL, WAITS_DUE);
    approval_kit_run_to_call(test);
    CHECK_EQ_U64(test, approval_kit_calls(), 1u);
}

static bool waits_page(ctest_t *test, const char *words) {
    return approval_kit_tool(test, POSTING_TOOL_WAITING, "{}") && approval_kit_says(words);
}

static void waits_goes_out_once(ctest_t *test, uint32_t calls) {
    approval_kit_run_to_call(test);
    CHECK_EQ_U64(test, approval_kit_calls(), calls + 1u);
    approval_kit_answer(test, ONLINE);
    for (uint32_t round = 0; round < 3u; round++) approval_kit_run_to_call(test);
    CHECK_EQ_U64(test, approval_kit_calls(), calls + 1u);
    CHECK(test, !waits_page(test, "the key store"));
}

static void t_a_locked_store_keeps_the_post_and_the_page_says_why(ctest_t *test) {
    waits_due(test);
    waits_driver(test, DRIVER_LOCKED);
    CHECK(test, waits_page(test, "waits, the key store is locked"));
    CHECK(test, waits_page(test, "unlock the key store: then Simple sends the post by itself"));
    CHECK(test, approval_kit_tool(test, POSTING_TOOL_ALERTS, "{}") && approval_kit_says("alerts: 0"));
    approval_kit_run_to_call(test);
    CHECK_EQ_U64(test, approval_kit_calls(), 1u);
    approval_kit_restart(test);
    CHECK(test, waits_page(test, "waits, the key store is locked"));
    waits_store_opens(test, 1u);
    waits_goes_out_once(test, 1u);
}

static void t_a_silent_store_is_named_and_a_new_key_changes_nothing_else(ctest_t *test) {
    waits_due(test);
    waits_driver(test, DRIVER_AWAY);
    CHECK(test, waits_page(test, "waits, the key store gives no answer"));
    waits_store(test, CHANNELS_STORE_LOCKED, 0u);
    CHECK(test, waits_page(test, "waits, the key store is locked"));
    waits_store_opens(test, 2u);
    waits_goes_out_once(test, 1u);
}

static void waits_a_day(ctest_t *test) {
    simclock_advance(&approval_kit_bench()->clock, DAY_S * 1000u);
    for (uint32_t round = 0; round < 3u; round++) approval_kit_run_to_call(test);
}

static void waits_due_before_a_far_event(ctest_t *test) {
    static const char *const pictures[] = {"poster"};
    const e2e_post_spec spec = {.num = APPROVAL_KIT_EVENT, .channel = WAITS_CHANNEL, .mode = 1u, .has_image = 1u, .image_count = 1u,
                                .variants = pictures,
                                .text = "Come and dance", .due_utc = WAITS_DUE, .event_after_s = 3u * DAY_S};
    approval_kit_open(test, WAITS_CHANNEL, 0u);
    approval_kit_event(test, POSTING_BENCH_START_UTC + 3 * DAY_S, 1u);
    CHECK_EQ_I64(test, e2e_schedule_to_due(approval_kit_bench(), &spec), EVSTEP_DONE);
    approval_kit_run_to_call(test);
    CHECK_EQ_U64(test, approval_kit_calls(), 1u);
}

static void t_after_a_day_a_person_is_asked(ctest_t *test) {
    waits_due_before_a_far_event(test);
    waits_driver(test, DRIVER_LOCKED);
    waits_a_day(test);
    waits_store_opens(test, 1u);
    for (uint32_t round = 0; round < 3u; round++) approval_kit_run_to_call(test);
    CHECK_EQ_U64(test, approval_kit_calls(), 1u);
    CHECK(test, waits_page(test, "waiting: 1"));
    CHECK(test, approval_kit_says("state=missed") && !approval_kit_says("the key store"));
    CHECK(test, approval_kit_tool(test, POSTING_TOOL_ALERTS, "{}") && approval_kit_says("alert kind=post_missed"));
}

static void t_a_missing_key_is_told_with_the_way_on(ctest_t *test) {
    channels_store_seen seen = {.at_utc = WAITS_DUE, .state = CHANNELS_STORE_OPEN, .held = {CHANNELS_STORE_KEY_THERE, CHANNELS_STORE_KEY_MISSING}};
    waits_due(test);
    CHECK_EQ_I64(test, posting_bench_step(approval_kit_bench(), CHANNELS_STORE_SEEN, &seen, sizeof seen), EVSTEP_DONE);
    waits_driver(test, DRIVER_NO_SECRET);
    CHECK(test, approval_kit_tool(test, POSTING_TOOL_ALERTS, "{}") && approval_kit_says("its key is missing in the key store"));
    CHECK(test, approval_kit_says("add the key in the key store; then the channel goes on by itself"));
    approval_kit_restart(test);
    waits_store_opens(test, 1u);
    CHECK(test, approval_kit_tool(test, POSTING_TOOL_ALERTS, "{}") && approval_kit_says("alerts: 0"));
    waits_goes_out_once(test, 1u);
}

static void t_a_refused_right_is_told_once_in_its_own_words(ctest_t *test) {
    channels_store_seen seen = {.at_utc = WAITS_DUE, .state = CHANNELS_STORE_OPEN, .held = {CHANNELS_STORE_KEY_THERE, CHANNELS_STORE_KEY_REFUSED}};
    waits_due(test);
    waits_driver(test, DRIVER_NO_SECRET);
    for (uint32_t look = 0; look < 2u; look++) {
        CHECK_EQ_I64(test, posting_bench_step(approval_kit_bench(), CHANNELS_STORE_SEEN, &seen, sizeof seen), EVSTEP_DONE);
        CHECK(test, approval_kit_tool(test, POSTING_TOOL_ALERTS, "{}") && approval_kit_says("alerts: 1 "));
        CHECK(test, approval_kit_says("the key store does not let Simple read a key it needs"));
        CHECK(test, approval_kit_says("give Simple the right to read its keys in the key store; then the channel goes on by itself"));
        approval_kit_restart(test);
    }
    waits_store_opens(test, 1u);
    CHECK(test, approval_kit_tool(test, POSTING_TOOL_ALERTS, "{}") && approval_kit_says("alerts: 0"));
    waits_goes_out_once(test, 1u);
}

CTEST_SUITE("posting_key_waits_system",
            {"a_missing_key_is_told_with_the_way_on", t_a_missing_key_is_told_with_the_way_on},
            {"a_refused_right_is_told_once_in_its_own_words", t_a_refused_right_is_told_once_in_its_own_words},
            {"a_locked_store_keeps_the_post_and_the_page_says_why", t_a_locked_store_keeps_the_post_and_the_page_says_why},
            {"a_silent_store_is_named_and_a_new_key_changes_nothing_else", t_a_silent_store_is_named_and_a_new_key_changes_nothing_else},
            {"after_a_day_a_person_is_asked", t_after_a_day_a_person_is_asked})
