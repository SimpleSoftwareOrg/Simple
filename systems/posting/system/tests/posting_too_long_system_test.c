#include <stdio.h>
#include <string.h>

#include "ctest/ctest.h"
#include "systems/posting/shared/posting_keys/posting_keys.h"
#include "systems/posting/system/tests/posting_approval_kit.h"

enum { LONG_BOT = 1, LONG_CAN_BOTH = EDITORIAL_CHAN_CAN_EDIT | EDITORIAL_CHAN_CAN_DELETE, LONG_SOON = POSTING_BENCH_START_UTC + 600 };

static const char LONG_SENT[] = "{\"ok\":true,\"result\":{\"message_id\":42,\"chat\":{\"id\":-1009998887776,\"type\":\"channel\"}}}";

static void long_limit(ctest_t *test, uint32_t most) {
    static unsigned char room[sizeof(editorial_channel_desc) + 5u];
    const editorial_channel_desc desc = {.text_max_chars = most, .caption_max_chars = most, .image_max_bytes = 1048576u,
                                         .sched_max_s = 86400u, .flags = LONG_CAN_BOTH, .media_formats = EDITORIAL_MEDIA_JPEG,
                                         .image_max = 1u, .channel = LONG_BOT, .mode = EDITORIAL_MODE_API, .outcome_class = 2u,
                                         .service = CHANNELS_SERVICE_BOT, .enabled = 1u, .image_rule = EDITORIAL_IMAGE_PUBLIC_HTTPS,
                                         .lang_count = 1u, .langs = {'e', 'n'}, .name_bytes = 5u};
    memcpy(room, &desc, sizeof desc);
    memcpy(room + sizeof desc, "group", 5u);
    CHECK_EQ_I64(test, posting_bench_step(approval_kit_bench(), EDITORIAL_CHANNEL_DESC, room, sizeof room), EVSTEP_DONE);
}

static void long_open(ctest_t *test) {
    const channels_key_changed key = {.at_utc = POSTING_BENCH_START_UTC, .change = 1u, .person = 1u,
                                      .key = POSTING_KEYS_TELEGRAM_BOT_LIVE, .action = CHANNELS_KEY_SET, .is_set = 1u, .fingerprint = {0x42u}};
    approval_kit_open(test, LONG_BOT, LONG_CAN_BOTH);
    CHECK_EQ_I64(test, posting_bench_step(approval_kit_bench(), CHANNELS_KEY_CHANGED, &key, sizeof key), EVSTEP_DONE);
}

static bool long_tool_says(ctest_t *test, uint16_t tool, const char *words) {
    CHECK(test, tool == POSTING_TOOL_SHOW ? approval_kit_post_tool(test, tool, "") : approval_kit_tool(test, tool, "{}"));
    return approval_kit_says(words);
}

static void long_time_passes(ctest_t *test) {
    for (uint32_t turn = 0; turn < 4u; turn++) approval_kit_run_to_call(test);
}

static void t_long_approve_refuses_what_cannot_be_sent(ctest_t *test) {
    long_open(test);
    approval_kit_draft(test, LONG_BOT);
    long_limit(test, 13u);
    CHECK(test, !approval_kit_approve(test));
    CHECK(test, approval_kit_says("Refused: its text is longer than the channel takes (1 too many: 14 characters, the channel takes 13)."
                                  " Call edit with a shorter text."));
    CHECK_EQ_U64(test, approval_kit_count(EDITORIAL_POST_APPROVED), 0u);
    CHECK(test, long_tool_says(test, POSTING_TOOL_SHOW, "`approve` refuses this post now: its text is longer than the channel takes"));
    CHECK(test, approval_kit_post_tool(test, POSTING_TOOL_EDIT, ",\"text\":\"Come and danc\"") && approval_kit_approve(test));
}

static void t_long_approve_period_refuses_alike(ctest_t *test) {
    char hash[EDITORIAL_HASH_BYTES * 2 + 1];
    char args[256];
    const char *found;
    long_open(test);
    approval_kit_draft(test, LONG_BOT);
    long_limit(test, 8u);
    CHECK(test, long_tool_says(test, POSTING_TOOL_SHOW, "content_hash: "));
    found = strstr(approval_kit_reply(), "content_hash: ");
    (void)snprintf(hash, sizeof hash, "%s", found == NULL ? "" : found + 14);
    (void)snprintf(args, sizeof args, "{\"from_utc\":1,\"to_utc\":4102444800,\"items\":"
                   "[{\"post_id\":\"100000000000000000000000000000%02x\",\"content_hash\":\"%s\"}]}",
                   APPROVAL_KIT_EVENT, hash);
    (void)approval_kit_tool(test, POSTING_TOOL_APPROVE_PERIOD, args);
    CHECK(test, approval_kit_says(" refused: its text is longer than the channel takes (6 too many: 14 characters, the channel takes 8)."
                                  " Call edit with a shorter text."));
    CHECK_EQ_U64(test, approval_kit_count(EDITORIAL_POST_APPROVED), 0u);
}

static void t_long_a_planned_post_is_named_and_never_sent(ctest_t *test) {
    long_open(test);
    approval_kit_schedule(test, LONG_BOT, LONG_SOON);
    long_limit(test, 8u);
    CHECK(test, long_tool_says(test, POSTING_TOOL_ALERTS, "nothing goes out: the text is longer than this channel takes now"));
    CHECK(test, long_tool_says(test, POSTING_TOOL_SHOW, "nothing goes out: the text is longer than this channel takes now"));
    long_time_passes(test);
    CHECK_EQ_U64(test, approval_kit_calls(), 0u);
    CHECK(test, long_tool_says(test, POSTING_TOOL_ALERTS, "alert kind=post_failed"));
    CHECK(test, long_tool_says(test, POSTING_TOOL_WAITING, "waiting: 1"));
}

static void t_long_a_correction_is_named_and_never_sent(ctest_t *test) {
    long_open(test);
    approval_kit_schedule(test, LONG_BOT, POSTING_BENCH_START_UTC + 90);
    for (uint32_t turn = 0; turn < 2u; turn++) (void)e2e_tick_kind(approval_kit_bench(), CHANNELS_CLOCK_TICK, 1u);
    approval_kit_answer(test, LONG_SENT);
    CHECK(test, approval_kit_post_tool(test, POSTING_TOOL_EDIT, ",\"text\":\"Changed again\"") && approval_kit_approve(test));
    long_limit(test, 8u);
    CHECK(test, long_tool_says(test, POSTING_TOOL_SHOW, "nothing changes online: the new text is longer than this channel takes now"));
    long_time_passes(test);
    CHECK_EQ_U64(test, approval_kit_calls(), 1u);
    CHECK(test, long_tool_says(test, POSTING_TOOL_WAITING, "the change did not arrive; the post is online with its old text"));
    CHECK(test, long_tool_says(test, POSTING_TOOL_ALERTS, "alert kind=held_back"));
}

CTEST_SUITE("posting_too_long_system",
            {"approve_refuses_what_cannot_be_sent", t_long_approve_refuses_what_cannot_be_sent},
            {"approve_period_refuses_alike", t_long_approve_period_refuses_alike},
            {"a_planned_post_is_named_and_never_sent", t_long_a_planned_post_is_named_and_never_sent},
            {"a_correction_is_named_and_never_sent", t_long_a_correction_is_named_and_never_sent})
