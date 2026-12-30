#include <stdio.h>
#include <string.h>

#include "ctest/ctest.h"
#include "systems/posting/shared/posting_keys/posting_keys.h"
#include "systems/posting/system/tests/posting_approval_kit.h"

enum {
    TRUTH_BOT = 1,
    TRUTH_CAN_BOTH = EDITORIAL_CHAN_CAN_EDIT | EDITORIAL_CHAN_CAN_DELETE,
    TRUTH_SOON = POSTING_BENCH_START_UTC + 600,
    TRUTH_PAST_DUE_S = 900,
    TRUTH_BEGUN_S = 12000,
    TRUTH_ENDED_S = 22000
};

static const char TRUTH_ONLINE[] =
    "{\"ok\":true,\"result\":{\"message_id\":42,\"chat\":{\"id\":-1009998887776,\"type\":\"channel\"}}}";
static const char TRUTH_REFUSED[] = "{\"ok\":false,\"error_code\":403,\"description\":\"Forbidden: not enough rights\"}";
static const char TRUTH_LOST_POST[] = "the channel gave no clear answer; the post may be online";
static const char TRUTH_LOST_EDIT[] = "the channel's answer was lost; the old text is online, the new one may be";
static const char TRUTH_OLD_ONLINE[] = "the old text is still online, unless the message is gone";
static char truth_alerts_snap[4096];
static char truth_show_snap[4096];
static char truth_wait_snap[4096];

static void truth_keep(char dest[4096]) { (void)snprintf(dest, 4096, "%s", approval_kit_reply()); }

static uint32_t truth_key_change;

static void truth_set_key(ctest_t *test, uint8_t is_set) {
    truth_key_change += 1u;
    channels_key_changed event = {.at_utc = POSTING_BENCH_START_UTC, .change = truth_key_change,
                                  .person = 1u, .key = POSTING_KEYS_TELEGRAM_BOT_LIVE,
                                  .action = is_set != 0u ? CHANNELS_KEY_SET : CHANNELS_KEY_REMOVED,
                                  .is_set = is_set};
    if (is_set != 0u) event.fingerprint[0] = 0x42u;
    CHECK_EQ_I64(test, posting_bench_step(approval_kit_bench(), CHANNELS_KEY_CHANGED, &event, sizeof event), EVSTEP_DONE);
}

static bool truth_resolve(ctest_t *test, uint32_t revision, const char *outcome) {
    uint8_t pub_id[EDITORIAL_ID_BYTES] = {0};
    char hex[33];
    char args[128];
    CHECK(test, publications_key(approval_kit_post()->post_id, revision, TRUTH_BOT, pub_id));
    for (uint32_t index = 0u; index < EDITORIAL_ID_BYTES; index++) {
        (void)snprintf(hex + index * 2u, 3u, "%02x", (unsigned)pub_id[index]);
    }
    (void)snprintf(args, sizeof args, "{\"pub_id\":\"%s\",\"outcome\":\"%s\"}", hex, outcome);
    return approval_kit_tool(test, POSTING_TOOL_RESOLVE, args);
}

static void truth_snap_and_restart(ctest_t *test) {
    CHECK(test, approval_kit_tool(test, POSTING_TOOL_ALERTS, "{}"));
    truth_keep(truth_alerts_snap);
    CHECK(test, approval_kit_post_tool(test, POSTING_TOOL_SHOW, ""));
    truth_keep(truth_show_snap);
    CHECK(test, approval_kit_tool(test, POSTING_TOOL_WAITING, "{}"));
    truth_keep(truth_wait_snap);
    approval_kit_restart(test);
    CHECK(test, approval_kit_tool(test, POSTING_TOOL_ALERTS, "{}") && strcmp(approval_kit_reply(), truth_alerts_snap) == 0);
    CHECK(test, approval_kit_post_tool(test, POSTING_TOOL_SHOW, "") && strcmp(approval_kit_reply(), truth_show_snap) == 0);
    CHECK(test, approval_kit_tool(test, POSTING_TOOL_WAITING, "{}") && strcmp(approval_kit_reply(), truth_wait_snap) == 0);
}

static void truth_expect_tool(ctest_t *test, uint16_t tool, const char *needle) {
    CHECK(test, approval_kit_tool(test, tool, "{}"));
    CHECK(test, approval_kit_says(needle));
}

static void truth_expect_show(ctest_t *test, const char *needle) {
    CHECK(test, approval_kit_post_tool(test, POSTING_TOOL_SHOW, ""));
    CHECK(test, approval_kit_says(needle));
}

static void truth_check_off_cycle(ctest_t *test) {
    CHECK_EQ_I64(test, e2e_set_switch(approval_kit_bench(), TRUTH_BOT, 0u), EVSTEP_DONE);
    truth_expect_tool(test, POSTING_TOOL_ALERTS, "publishing is switched off");
    approval_kit_restart(test);
    truth_expect_tool(test, POSTING_TOOL_ALERTS, "publishing is switched off");
    CHECK_EQ_I64(test, e2e_set_switch(approval_kit_bench(), TRUTH_BOT, 1u), EVSTEP_DONE);
    truth_expect_tool(test, POSTING_TOOL_ALERTS, "alerts: 0 ");
}

static void t_truth_planned_off_key_and_too_long_toggle(ctest_t *test) {
    approval_kit_open(test, TRUTH_BOT, TRUTH_CAN_BOTH);
    truth_set_key(test, 1u);
    approval_kit_schedule(test, TRUTH_BOT, TRUTH_SOON);
    truth_expect_tool(test, POSTING_TOOL_ALERTS, "alerts: 0 ");
    truth_check_off_cycle(test);
    truth_set_key(test, 0u);
    truth_expect_tool(test, POSTING_TOOL_ALERTS, "key of this channel is missing");
    truth_set_key(test, 1u);
    truth_expect_tool(test, POSTING_TOOL_ALERTS, "alerts: 0 ");
}

static void truth_set_short_limit(ctest_t *test) {
    static unsigned char room[sizeof(editorial_channel_desc) + 5u];
    editorial_channel_desc desc = {.text_max_chars = 8u, .caption_max_chars = 8u, .image_max_bytes = 1048576u,
                                   .sched_max_s = 86400u, .flags = TRUTH_CAN_BOTH, .media_formats = EDITORIAL_MEDIA_JPEG,
                                   .image_max = 1u, .channel = TRUTH_BOT, .mode = EDITORIAL_MODE_API, .outcome_class = 2u,
                                   .service = CHANNELS_SERVICE_BOT, .enabled = 1u,
                                   .image_rule = EDITORIAL_IMAGE_PUBLIC_HTTPS, .lang_count = 1u,
                                   .langs = {'e', 'n'}, .name_bytes = 5u};
    memcpy(room, &desc, sizeof desc);
    memcpy(room + sizeof desc, "group", 5u);
    CHECK_EQ_I64(test, posting_bench_step(approval_kit_bench(), EDITORIAL_CHANNEL_DESC, room, sizeof desc + 5u), EVSTEP_DONE);
}

static void t_truth_planned_too_long_clears_when_shortened(ctest_t *test) {
    approval_kit_open(test, TRUTH_BOT, TRUTH_CAN_BOTH);
    truth_set_key(test, 1u);
    approval_kit_schedule(test, TRUTH_BOT, TRUTH_SOON);
    truth_set_short_limit(test);
    CHECK(test, approval_kit_tool(test, POSTING_TOOL_ALERTS, "{}") && approval_kit_says("longer than this channel takes"));
    CHECK(test, approval_kit_post_tool(test, POSTING_TOOL_WITHDRAW, ""));
    CHECK(test, approval_kit_post_tool(test, POSTING_TOOL_EDIT, ",\"text\":\"Short\""));
    CHECK(test, approval_kit_approve(test));
    approval_kit_schedule(test, TRUTH_BOT, TRUTH_SOON);
    CHECK(test, approval_kit_tool(test, POSTING_TOOL_ALERTS, "{}") && approval_kit_says("alerts: 0 "));
}

static void truth_let_settle_unknown(ctest_t *test, uint32_t calls) {
    const e2e_answer_spec busy = {.status = 503u, .exchanged = 1u, .body = "{}"};
    for (uint32_t turn = 0u; turn < 12u; turn++) {
        CHECK_EQ_I64(test, e2e_tick_kind(approval_kit_bench(), EDITORIAL_CLOCK_TICK, 1u), EVSTEP_DONE);
        CHECK_EQ_I64(test, e2e_tick_channels(approval_kit_bench(), 5u), EVSTEP_DONE);
        if (approval_kit_calls() > calls) {
            calls = approval_kit_calls();
            CHECK_EQ_I64(test, e2e_answer_latest_go(approval_kit_bench(), &busy), EVSTEP_DONE);
        }
        CHECK(test, approval_kit_tool(test, POSTING_TOOL_ALERTS, "{}"));
        if (approval_kit_says("action=resolve pub_id=")) return;
    }
}

static void t_truth_lost_post_shows_sent_to_and_wait_doubt_across_restart(ctest_t *test) {
    approval_kit_open(test, TRUTH_BOT, TRUTH_CAN_BOTH);
    approval_kit_schedule(test, TRUTH_BOT, TRUTH_SOON);
    approval_kit_run_to_call(test);
    truth_let_settle_unknown(test, 1u);
    truth_expect_tool(test, POSTING_TOOL_ALERTS, TRUTH_LOST_POST);
    truth_expect_show(test, TRUTH_LOST_POST);
    CHECK(test, approval_kit_says("place: sent to "));
    CHECK(test, !approval_kit_says("place: goes to "));
    truth_expect_tool(test, POSTING_TOOL_WAITING, TRUTH_LOST_POST);
    CHECK(test, approval_kit_says("resolve"));
    truth_snap_and_restart(test);
    CHECK(test, truth_resolve(test, 1u, "not_online"));
    truth_expect_tool(test, POSTING_TOOL_ALERTS, "alerts: 0 ");
}

static void truth_expect_lost_edit(ctest_t *test) {
    truth_expect_tool(test, POSTING_TOOL_ALERTS, TRUTH_LOST_EDIT);
    CHECK(test, !approval_kit_says("the post may be online"));
    truth_expect_show(test, TRUTH_LOST_EDIT);
    CHECK(test, !approval_kit_says("the post may be online"));
    truth_expect_tool(test, POSTING_TOOL_WAITING, TRUTH_LOST_EDIT);
    CHECK(test, !approval_kit_says("the post may be online"));
}

static void t_truth_lost_correction_never_says_post_may_be_online(ctest_t *test) {
    approval_kit_open(test, TRUTH_BOT, TRUTH_CAN_BOTH);
    approval_kit_schedule(test, TRUTH_BOT, TRUTH_SOON);
    approval_kit_run_to_call(test);
    approval_kit_answer(test, TRUTH_ONLINE);
    CHECK(test, approval_kit_post_tool(test, POSTING_TOOL_EDIT, ",\"text\":\"Changed\""));
    CHECK(test, approval_kit_approve(test));
    approval_kit_run_to_call(test);
    truth_let_settle_unknown(test, 2u);
    truth_expect_lost_edit(test);
    truth_snap_and_restart(test);
    CHECK(test, truth_resolve(test, 2u, "online"));
    truth_expect_tool(test, POSTING_TOOL_ALERTS, "alerts: 0 ");
}

static void t_truth_refused_correction_waiting_says_old_text_online(ctest_t *test) {
    const e2e_answer_spec refused = {.status = 403u, .exchanged = 1u, .body = TRUTH_REFUSED};
    approval_kit_open(test, TRUTH_BOT, TRUTH_CAN_BOTH);
    approval_kit_schedule(test, TRUTH_BOT, TRUTH_SOON);
    approval_kit_run_to_call(test);
    approval_kit_answer(test, TRUTH_ONLINE);
    CHECK(test, approval_kit_post_tool(test, POSTING_TOOL_EDIT, ",\"text\":\"Changed\"") && approval_kit_approve(test));
    approval_kit_run_to_call(test);
    CHECK_EQ_I64(test, e2e_answer_latest_go(approval_kit_bench(), &refused), EVSTEP_DONE);
    e2e_drain_editorial(approval_kit_bench(), 3);
    CHECK(test, approval_kit_tool(test, POSTING_TOOL_WAITING, "{}") && approval_kit_says(TRUTH_OLD_ONLINE));
    CHECK(test, approval_kit_post_tool(test, POSTING_TOOL_SHOW, "") && approval_kit_says(TRUTH_OLD_ONLINE));
    truth_snap_and_restart(test);
}

static void truth_add_term(ctest_t *test, const char *word) {
    static _Alignas(8) unsigned char room[sizeof(editorial_rule_term) + 32u];
    const size_t len = strlen(word);
    const editorial_rule_term term = {.term_bytes = (uint8_t)len};
    memcpy(room, &term, sizeof term);
    memcpy(room + sizeof term, word, len);
    CHECK_EQ_I64(test, posting_bench_step(approval_kit_bench(), EDITORIAL_RULE_TERM_ADDED, room,
                                          (uint32_t)(sizeof term + len)),
                 EVSTEP_DONE);
}

static void truth_forbid_prices(ctest_t *test) {
    const editorial_rule_cadence_set rule = {.channel = TRUTH_BOT, .max_per_day = 250u,
                                             .pref_hour = 12u, .forbid_prices = 1u, .order_rank = TRUTH_BOT};
    CHECK_EQ_I64(test, posting_bench_step(approval_kit_bench(), EDITORIAL_RULE_CADENCE_SET, &rule, sizeof rule),
                 EVSTEP_DONE);
}

static void truth_prepare_rule_post(ctest_t *test, bool is_price, bool is_live) {
    char sched_args[64];
    const char *first_text = is_price ? ",\"text\":\"Entry 20 EUR\"" : ",\"text\":\"Come for free drinks\"";
    const char *live_text = is_price ? ",\"text\":\"Entry 20 EUR now\"" : ",\"text\":\"More free drinks\"";
    (void)snprintf(sched_args, sizeof sched_args, ",\"due_utc\":%lld", (long long)TRUTH_SOON);
    approval_kit_open(test, TRUTH_BOT, TRUTH_CAN_BOTH);
    truth_set_key(test, 1u);
    approval_kit_schedule(test, TRUTH_BOT, TRUTH_SOON);
    CHECK(test, approval_kit_post_tool(test, POSTING_TOOL_WITHDRAW, ""));
    CHECK(test, approval_kit_post_tool(test, POSTING_TOOL_EDIT, first_text));
    CHECK(test, approval_kit_approve(test));
    CHECK(test, approval_kit_post_tool(test, POSTING_TOOL_SCHEDULE, sched_args));
    if (!is_live) return;
    approval_kit_run_to_call(test);
    approval_kit_answer(test, TRUTH_ONLINE);
    CHECK(test, approval_kit_post_tool(test, POSTING_TOOL_EDIT, live_text));
    CHECK_EQ_I64(test, e2e_set_switch(approval_kit_bench(), TRUTH_BOT, 0u), EVSTEP_DONE);
    CHECK(test, approval_kit_approve(test));
}

static void truth_check_rule_open(ctest_t *test, bool is_price, bool is_live) {
    const char *needle = is_price ? "the text contains \"20 EUR\"" : "the text contains \"free drinks\"";
    truth_expect_tool(test, POSTING_TOOL_WAITING, needle);
    if (is_live) CHECK(test, approval_kit_says("or leave it as it is") && !approval_kit_says("or withdraw it"));
    CHECK(test, approval_kit_post_tool(test, POSTING_TOOL_SHOW, ""));
    if (!is_live) CHECK(test, approval_kit_says(needle));
}

static void truth_check_rule_past_due(ctest_t *test, bool is_price, bool is_live) {
    const char *short_needle = is_price ? "20 EUR" : "free drinks";
    CHECK_EQ_I64(test, e2e_tick_kind(approval_kit_bench(), EDITORIAL_CLOCK_TICK, TRUTH_PAST_DUE_S), EVSTEP_DONE);
    CHECK(test, approval_kit_tool(test, POSTING_TOOL_ALERTS, "{}"));
    if (!is_live) CHECK(test, approval_kit_says(short_needle));
}

static void truth_check_rule_closed(ctest_t *test, bool is_live) {
    const char *over_needle = is_live ? "the event is over, so this new text was not sent"
                                      : "the event is over, nothing to do";
    CHECK_EQ_I64(test, e2e_tick_kind(approval_kit_bench(), EDITORIAL_CLOCK_TICK, TRUTH_BEGUN_S), EVSTEP_DONE);
    CHECK(test, approval_kit_post_tool(test, POSTING_TOOL_SHOW, ""));
    if (!is_live) CHECK(test, !approval_kit_says("posting_rule_set") && approval_kit_says("the event has begun, nothing to do"));
    CHECK_EQ_I64(test, e2e_tick_kind(approval_kit_bench(), EDITORIAL_CLOCK_TICK, TRUTH_ENDED_S), EVSTEP_DONE);
    truth_expect_show(test, over_needle);
    CHECK(test, !approval_kit_says("posting_rule_set"));
}

static void truth_check_rule_phases(ctest_t *test, bool is_price, bool is_live) {
    truth_prepare_rule_post(test, is_price, is_live);
    if (is_price) truth_forbid_prices(test);
    else truth_add_term(test, "free drinks");
    CHECK_EQ_I64(test, e2e_tick_kind(approval_kit_bench(), EDITORIAL_CLOCK_TICK, 5u), EVSTEP_DONE);
    e2e_drain_editorial(approval_kit_bench(), 5);
    truth_check_rule_open(test, is_price, is_live);
    truth_check_rule_past_due(test, is_price, is_live);
    truth_check_rule_closed(test, is_live);
}

static void t_truth_rule_hold_word_planned_and_live(ctest_t *test) {
    truth_check_rule_phases(test, false, false);
    truth_check_rule_phases(test, false, true);
}

static void t_truth_rule_hold_price_planned_and_live(ctest_t *test) {
    truth_check_rule_phases(test, true, false);
    truth_check_rule_phases(test, true, true);
}

CTEST_SUITE("posting_alerts_truth_system",
            {"planned_off_key_and_too_long_toggle", t_truth_planned_off_key_and_too_long_toggle},
            {"planned_too_long_clears_when_shortened", t_truth_planned_too_long_clears_when_shortened},
            {"lost_post_shows_sent_to_and_wait_doubt_across_restart", t_truth_lost_post_shows_sent_to_and_wait_doubt_across_restart},
            {"lost_correction_never_says_post_may_be_online", t_truth_lost_correction_never_says_post_may_be_online},
            {"refused_correction_waiting_says_old_text_online", t_truth_refused_correction_waiting_says_old_text_online},
            {"rule_hold_word_planned_and_live", t_truth_rule_hold_word_planned_and_live},
            {"rule_hold_price_planned_and_live", t_truth_rule_hold_price_planned_and_live})
