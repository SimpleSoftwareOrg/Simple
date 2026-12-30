#include <string.h>

#include "ctest/ctest.h"
#include "systems/posting/shared/posting_keys/posting_keys.h"
#include "systems/posting/system/walks/tests/posting_walk_rules.h"

static uint32_t over_count(const char *words) {
    uint32_t count = 0u;
    for (const char *found = strstr(approval_kit_reply(), words); found != NULL; found = strstr(found + 1, words)) count += 1u;
    return count;
}

static void over_enabled(ctest_t *test, uint8_t enabled) {
    static _Alignas(8) unsigned char room[sizeof(editorial_channel_set) + 4u];
    const editorial_channel_set item = {.channel = walk_now()->channel, .mode = EDITORIAL_MODE_API, .enabled = enabled,
                                        .lang_count = 1u, .name_bytes = 4u};
    memcpy(room, &item, sizeof item);
    memcpy(room + sizeof item, "chan", 4u);
    CHECK_EQ_I64(test, posting_bench_step(approval_kit_bench(), EDITORIAL_CHANNEL_SET, room, sizeof room), EVSTEP_DONE);
}

static void over_key_change(ctest_t *test, uint32_t change, bool there) {
    channels_key_changed event = {.at_utc = POSTING_BENCH_START_UTC + (int64_t)change, .change = change,
                                  .key = POSTING_KEYS_TELEGRAM_BOT_LIVE, .person = 1u,
                                  .action = there ? CHANNELS_KEY_SET : CHANNELS_KEY_REMOVED, .is_set = there ? 1u : 0u};
    if (there) event.fingerprint[0] = 0x42u;
    CHECK_EQ_I64(test, posting_bench_step(approval_kit_bench(), CHANNELS_KEY_CHANGED, &event, sizeof event), EVSTEP_DONE);
}

static void over_pause(ctest_t *test) {
    const int64_t due_utc = POSTING_BENCH_START_UTC + (int64_t)approval_kit_bench()->tick_at_s + 10;
    calendar_event_set event = {.start_utc = APPROVAL_KIT_START + 86400, .end_utc = APPROVAL_KIT_START + 90000,
                                .brand = 1u, .status = 1u};
    const e2e_post_spec spec = {.num = 42u, .channel = walk_now()->channel, .mode = 1u, .text = "Other show",
                                .event_after_s = 93600u, .due_utc = due_utc};
    const e2e_answer_spec answer = {.status = 429u, .exchanged = 1u,
                                    .body = "{\"ok\":false,\"error_code\":429,\"description\":\"Too Many Requests\",\"parameters\":{\"retry_after\":100000}}"};
    posting_bench_id(event.event_id, 0x20u, 42u);
    CHECK_EQ_I64(test, posting_bench_routed(approval_kit_bench(), POSTING_FOREIGN_CALENDAR_EVENT_SET, &event, sizeof event), EVSTEP_DONE);
    CHECK_EQ_I64(test, e2e_schedule_to_due(approval_kit_bench(), &spec), EVSTEP_DONE);
    CHECK_EQ_I64(test, e2e_tick_kind(approval_kit_bench(), EDITORIAL_CLOCK_TICK, 20u), EVSTEP_DONE);
    CHECK_EQ_I64(test, e2e_tick_channels(approval_kit_bench(), 1u), EVSTEP_DONE);
    CHECK_EQ_I64(test, e2e_answer_latest_go(approval_kit_bench(), &answer), EVSTEP_DONE);
    e2e_drain_editorial(approval_kit_bench(), 3);
}

static void over_check_show(ctest_t *test) {
    CHECK(test, walk_post_tool(test, POSTING_TOOL_SHOW, ""));
    CHECK(test, approval_kit_says("do: the event is over, so this new text was not sent; the old text is still online. Nothing to do\n"));
    CHECK(test, !approval_kit_says("refused:"));
    CHECK(test, !approval_kit_says("the channel refused"));
    CHECK(test, !approval_kit_says("call edit"));
    CHECK(test, !approval_kit_says("action="));
    CHECK_EQ_U64(test, over_count("state: not sent, the event is over\n"), 1u);
    CHECK_EQ_U64(test, over_count("not sent, the event is over"), 2u);
    CHECK(test, !approval_kit_says("waits"));
}

static void t_says_event_over_once(ctest_t *test) {
    CHECK(test, walk_play(test, "lea"));
    CHECK(test, walk_act(test, 'O'));
    over_check_show(test);
}

static void t_with_publishing_off(ctest_t *test) {
    CHECK(test, walk_play(test, "lea"));
    CHECK(test, walk_act(test, 's'));
    CHECK(test, walk_act(test, 'O'));
    over_check_show(test);
}

static void t_on_disabled_channel(ctest_t *test) {
    CHECK(test, walk_play(test, "lea"));
    over_enabled(test, 0u);
    CHECK(test, walk_act(test, 'O'));
    over_check_show(test);
}

static void t_a_text_handed_over_before_a_pause_is_not_called_refused(ctest_t *test) {
    CHECK(test, walk_play(test, "lea"));
    over_pause(test);
    CHECK(test, walk_act(test, 'O'));
    CHECK(test, walk_post_tool(test, POSTING_TOOL_SHOW, ""));
    CHECK(test, approval_kit_says("state: waits, the channel asked for a pause\n"));
    CHECK(test, !approval_kit_says("refused"));
    CHECK(test, !approval_kit_says("call edit"));
}

static void t_without_key(ctest_t *test) {
    CHECK(test, walk_play(test, "lea"));
    over_key_change(test, 1u, true);
    over_key_change(test, 2u, false);
    CHECK(test, walk_act(test, 'O'));
    over_check_show(test);
}

CTEST_SUITE("posting_correction_over",
            {"says_event_over_once", t_says_event_over_once},
            {"with_publishing_off", t_with_publishing_off},
            {"on_disabled_channel", t_on_disabled_channel},
            {"a_text_handed_over_before_a_pause_is_not_called_refused", t_a_text_handed_over_before_a_pause_is_not_called_refused},
            {"without_key", t_without_key})
