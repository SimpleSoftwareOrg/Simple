#include <stdio.h>
#include <string.h>

#include "ctest/ctest.h"
#include "systems/posting/system/tests/posting_approval_kit.h"

enum {
    OLDER_SYS_BOT = 1,
    OLDER_SYS_GOOGLE = 3,
    OLDER_SYS_CAN_BOTH = 3,
    OLDER_SYS_SOON = POSTING_BENCH_START_UTC + 50,
    OLDER_SYS_WATCH_S = 900,
    OLDER_SYS_TICKS = 40,
    OLDER_SYS_SHORT_TICKS = 8,
    OLDER_SYS_SHORT_S = 5
};

static const char older_sys_settle_head[] =
    "settle first: an earlier change of this post has no answer yet; call resolve with pub_id=";
static const char older_sys_settle_tail[] =
    ", then decide about the new text";
static const char older_sys_look_rejected[] =
    "look first: the channel has rejected the message that is online "
    "and does not say whether an older version is there; "
    "open the channel and look, then decide about the new text";
static const char older_sys_look_gone_head[] =
    "look first: a later look did not find the message on the channel; "
    "open the channel and look; only if the post is really gone: withdraw it, "
    "call edit, approve it and schedule it again; "
    "if it is there, call resolve with pub_id=";
static const char older_sys_look_gone_tail[] = " and outcome online";
static char older_sys_look_gone[320];

static char older_sys_line[256];
static char older_sys_row[512];

static void older_sys_build_settle(ctest_t *test, uint32_t revision, uint8_t channel) {
    uint8_t pub_id[EDITORIAL_ID_BYTES] = {0};
    char hex[33];
    size_t head_len = strlen(older_sys_settle_head);
    size_t tail_len = strlen(older_sys_settle_tail);
    CHECK(test, publications_key(approval_kit_post()->post_id, revision, channel, pub_id));
    for (uint32_t idx = 0u; idx < EDITORIAL_ID_BYTES; idx++) {
        (void)snprintf(hex + 2u * idx, 3u, "%02x", (unsigned)pub_id[idx]);
    }
    memcpy(older_sys_line, older_sys_settle_head, head_len);
    memcpy(older_sys_line + head_len, hex, 32u);
    memcpy(older_sys_line + head_len + 32u, older_sys_settle_tail, tail_len + 1u);
}

static void older_sys_wait_unknown(ctest_t *test, uint32_t turn) {
    const e2e_answer_spec busy = {.status = 503, .exchanged = 1u, .body = "{}"};
    const uint32_t calls = approval_kit_calls();
    CHECK_EQ_I64(test, e2e_tick_kind(approval_kit_bench(), EDITORIAL_CLOCK_TICK, 1u), EVSTEP_DONE);
    CHECK_EQ_I64(test, e2e_tick_channels(approval_kit_bench(),
                                         turn < OLDER_SYS_SHORT_TICKS ? OLDER_SYS_SHORT_S : OLDER_SYS_WATCH_S),
                 EVSTEP_DONE);
    if (approval_kit_calls() != calls) {
        CHECK_EQ_I64(test, e2e_answer_latest_go(approval_kit_bench(), &busy), EVSTEP_DONE);
    }
}

static void older_sys_settle_until_waits(ctest_t *test) {
    for (uint32_t turn = 0u; turn < OLDER_SYS_TICKS; turn++) {
        CHECK(test, approval_kit_tool(test, POSTING_TOOL_ALERTS, "{}"));
        if (approval_kit_says(" action=resolve pub_id=")) return;
        older_sys_wait_unknown(test, turn);
    }
    CHECK(test, false);
}

static void older_sys_check_note(ctest_t *test, const char *sentence) {
    CHECK(test, approval_kit_post_tool(test, POSTING_TOOL_SHOW, ""));
    CHECK(test, approval_kit_says(sentence));
    CHECK(test, approval_kit_tool(test, POSTING_TOOL_WAITING, "{}"));
    CHECK(test, approval_kit_says(" reason="));
    CHECK(test, approval_kit_says(sentence));
}

static void older_sys_check_note_and_approve(ctest_t *test, const char *sentence) {
    older_sys_check_note(test, sentence);
    if (!approval_kit_approve(test)) CHECK_EQ_STR(test, approval_kit_reply(), "ok");
}

static void t_older_sys_lost_change_shows_and_approves(ctest_t *test) {
    approval_kit_open(test, OLDER_SYS_BOT, OLDER_SYS_CAN_BOTH);
    approval_kit_schedule(test, OLDER_SYS_BOT, OLDER_SYS_SOON);
    approval_kit_run_to_call(test);
    approval_kit_answer(test, "{\"ok\":true,\"result\":{\"message_id\":42}}");
    CHECK(test, approval_kit_post_tool(test, POSTING_TOOL_EDIT, ",\"text\":\"Second text\"") &&
                    approval_kit_approve(test));
    approval_kit_run_to_call(test);
    older_sys_settle_until_waits(test);
    approval_kit_event(test, APPROVAL_KIT_START + 3600, 1u);
    e2e_drain_editorial(approval_kit_bench(), 3);
    CHECK_EQ_U64(test, approval_kit_post()->state, EDITORIAL_POST_STALE_STATE);
    CHECK(test, approval_kit_post_tool(test, POSTING_TOOL_EDIT, ",\"text\":\"Third text\""));
    CHECK_EQ_U64(test, approval_kit_post()->state, EDITORIAL_POST_DRAFT);
    older_sys_build_settle(test, 2u, OLDER_SYS_BOT);
    older_sys_check_note_and_approve(test, older_sys_line);
}

static void older_sys_google_watch_answer(ctest_t *test, uint16_t status, const char *body) {
    e2e_answer_spec answer = {.status = status, .exchanged = 1u, .body = body};
    uint32_t looks = approval_kit_count(CHANNELS_WATCH_STARTED);
    CHECK_EQ_I64(test, e2e_tick_kind(approval_kit_bench(), CHANNELS_CLOCK_TICK, 1u), EVSTEP_DONE);
    CHECK_EQ_I64(test, e2e_tick_channels_only(approval_kit_bench(), OLDER_SYS_WATCH_S), EVSTEP_DONE);
    CHECK_EQ_U64(test, approval_kit_count(CHANNELS_WATCH_STARTED), looks + 1u);
    CHECK_EQ_I64(test, e2e_answer_latest_go(approval_kit_bench(), &answer), EVSTEP_DONE);
    e2e_drain_editorial(approval_kit_bench(), 3);
}

static void t_older_sys_rejected_after_shows_and_approves(ctest_t *test) {
    approval_kit_open(test, OLDER_SYS_GOOGLE, OLDER_SYS_CAN_BOTH);
    approval_kit_schedule(test, OLDER_SYS_GOOGLE, OLDER_SYS_SOON);
    approval_kit_run_to_call(test);
    approval_kit_answer(test, "{\"name\":\"accounts/100001/locations/200002/localPosts/live41\",\"state\":\"LIVE\"}");
    older_sys_google_watch_answer(test, 200,
                                  "{\"name\":\"accounts/100001/locations/200002/localPosts/live41\",\"state\":\"REJECTED\"}");
    CHECK(test, approval_kit_post_tool(test, POSTING_TOOL_EDIT, ",\"text\":\"New text after reject\""));
    older_sys_check_note_and_approve(test, older_sys_look_rejected);
}

static void older_sys_build_gone(ctest_t *test, uint32_t revision, uint8_t channel) {
    uint8_t pub_id[EDITORIAL_ID_BYTES] = {0};
    char hex[33];
    CHECK(test, publications_key(approval_kit_post()->post_id, revision, channel, pub_id));
    for (uint32_t idx = 0u; idx < EDITORIAL_ID_BYTES; idx++) {
        (void)snprintf(hex + 2u * idx, 3u, "%02x", (unsigned)pub_id[idx]);
    }
    (void)snprintf(older_sys_look_gone, sizeof older_sys_look_gone, "%s%s%s",
                   older_sys_look_gone_head, hex, older_sys_look_gone_tail);
}

static void older_sys_check_gone_row(ctest_t *test) {
    char post_hex[33];
    const char *line;
    const char *eol;
    for (uint32_t idx = 0u; idx < EDITORIAL_ID_BYTES; idx++) {
        (void)snprintf(post_hex + 2u * idx, 3u, "%02x", (unsigned)approval_kit_post()->post_id[idx]);
    }
    (void)snprintf(older_sys_row, sizeof older_sys_row,
                   "post %s rev=2 ch=3 state=draft ts=%lld action=show reason=%s",
                   post_hex, (long long)(approval_kit_post()->created_us / 1000000), older_sys_look_gone);
    line = strstr(approval_kit_reply(), older_sys_row);
    CHECK(test, line != NULL);
    if (line == NULL) return;
    eol = strchr(line, '\n');
    CHECK(test, strstr(line, " do=") == NULL || (eol != NULL && strstr(line, " do=") > eol));
}

static void t_older_sys_gone_shows_refuses_then_rejects(ctest_t *test) {
    approval_kit_open(test, OLDER_SYS_GOOGLE, OLDER_SYS_CAN_BOTH);
    approval_kit_schedule(test, OLDER_SYS_GOOGLE, OLDER_SYS_SOON);
    approval_kit_run_to_call(test);
    approval_kit_answer(test, "{\"name\":\"accounts/100001/locations/200002/localPosts/live41\",\"state\":\"LIVE\"}");
    CHECK(test, approval_kit_post_tool(test, POSTING_TOOL_EDIT, ",\"text\":\"New text after gone\""));
    older_sys_google_watch_answer(test, 404, "{}");
    older_sys_google_watch_answer(test, 404, "{}");
    older_sys_google_watch_answer(test, 404, "{}");
    older_sys_build_gone(test, 1u, OLDER_SYS_GOOGLE);
    older_sys_check_note(test, older_sys_look_gone);
    older_sys_check_gone_row(test);
    CHECK(test, !approval_kit_approve(test));
    CHECK(test, approval_kit_says("Not changed: a later look did not find this post on the channel."));
    CHECK(test, approval_kit_post_tool(test, POSTING_TOOL_REJECT, ",\"reason_code\":1"));
    CHECK(test, approval_kit_tool(test, POSTING_TOOL_WAITING, "{}"));
    CHECK(test, approval_kit_says("waiting: 0"));
}

CTEST_SUITE("posting_older_note_system",
            {"lost_change_shows_and_approves", t_older_sys_lost_change_shows_and_approves},
            {"rejected_after_shows_and_approves", t_older_sys_rejected_after_shows_and_approves},
            {"gone_shows_refuses_then_rejects", t_older_sys_gone_shows_refuses_then_rejects})
