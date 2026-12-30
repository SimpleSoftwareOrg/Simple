#include <stdio.h>
#include <string.h>

#include "ctest/ctest.h"
#include "systems/posting/system/tests/posting_notices_kit.h"
#include "systems/posting/system/walks/tests/posting_walk_rules.h"

enum { TRUTH_ROW_MAX = 2048, TRUTH_REPLY_MAX = 4096, TRUTH_ARGS_MAX = 256 };

typedef struct truth_verdict {
    uint8_t says_approve;
    uint8_t says_refuses;
    uint8_t reserved[6];
} truth_verdict;

static char truth_row[TRUTH_ROW_MAX];
static char truth_last_reply[TRUTH_REPLY_MAX];
static char truth_notice[TRUTH_REPLY_MAX];

static bool truth_row_has(const char *reply, const char *post_hex, const char *words) {
    const char *line = reply;
    while (line != NULL) {
        size_t span;
        if (*line == '\n') line += 1;
        span = strcspn(line, "\n");
        if (span >= sizeof truth_row) span = sizeof truth_row - 1u;
        memcpy(truth_row, line, span);
        truth_row[span] = '\0';
        if (strstr(truth_row, post_hex) != NULL && strstr(truth_row, words) != NULL) return true;
        line = strchr(line, '\n');
    }
    return false;
}

static bool truth_post_claims_approve(const char *reply, const char *post_hex) {
    char row_start[48];
    char action_for[96];
    const char *line = reply;
    (void)snprintf(row_start, sizeof row_start, "post %s ", post_hex);
    (void)snprintf(action_for, sizeof action_for, "action=approve post_id=%s", post_hex);
    while (line != NULL) {
        size_t span;
        if (*line == '\n') line += 1;
        span = strcspn(line, "\n");
        if (span >= sizeof truth_row) span = sizeof truth_row - 1u;
        memcpy(truth_row, line, span);
        truth_row[span] = '\0';
        if (strstr(truth_row, action_for) != NULL) return true;
        if (strncmp(truth_row, row_start, strlen(row_start)) == 0 &&
            (strstr(truth_row, " action=approve ") != NULL || strstr(truth_row, "then approve it") != NULL ||
             strstr(truth_row, " approve it again") != NULL || strstr(truth_row, "approve this new text") != NULL)) {
            return true;
        }
        line = strchr(line, '\n');
    }
    return false;
}

static bool truth_post_claims_refuses(const char *reply, const char *post_hex) {
    if (truth_row_has(reply, post_hex, "`approve` refuses this post now")) return true;
    if (truth_row_has(reply, post_hex, "approve refuses it now")) return true;
    return false;
}

static bool truth_group_claims_approve(const char *reply, const char *post_hex) {
    char want[96];
    (void)snprintf(want, sizeof want, "action=approve post_id=%s", post_hex);
    return truth_row_has(reply, post_hex, want);
}

static bool truth_notice_claims_approve(const char *notice) {
    return strstr(notice, "look at it with show, then approve it") != NULL;
}

static bool truth_notice_claims_refuses(const char *notice) {
    return strstr(notice, "approve refuses it now, and show says why") != NULL;
}

static void truth_merge(truth_verdict *out, bool approves, bool refuses) {
    if (approves) out->says_approve = 1u;
    if (refuses) out->says_refuses = 1u;
}

static bool truth_try_approve(ctest_t *test, const char *post_hex) {
    static char args[TRUTH_ARGS_MAX];
    const char *hash;
    (void)snprintf(args, sizeof args, "{\"post_id\":\"%s\"}", post_hex);
    CHECK(test, approval_kit_tool(test, POSTING_TOOL_SHOW, args));
    hash = strstr(approval_kit_reply(), "content_hash: ");
    if (hash == NULL || strncmp(hash + 14, "none", 4) == 0) return false;
    (void)snprintf(args, sizeof args, "{\"post_id\":\"%s\",\"content_hash\":\"%.64s\"}", post_hex, hash + 14);
    return approval_kit_tool(test, POSTING_TOOL_APPROVE, args);
}

static bool truth_show_claims_approve(const char *reply) {
    return strstr(reply, "then approve it") != NULL || strstr(reply, " approve it again") != NULL || strstr(reply, "approve this new text") != NULL;
}

static bool truth_show_claims_refuses(const char *reply) {
    return strstr(reply, "`approve` refuses this post now") != NULL;
}

static void truth_check_reply(truth_verdict *verdict, const char *reply, const char *post_hex) {
    truth_merge(verdict, truth_post_claims_approve(reply, post_hex),
                truth_post_claims_refuses(reply, post_hex));
}

static void truth_gather_post(ctest_t *test, const char *post_hex, bool check_last, truth_verdict *verdict) {
    static char args[TRUTH_ARGS_MAX];
    if (check_last) truth_check_reply(verdict, truth_last_reply, post_hex);
    CHECK(test, approval_kit_tool(test, POSTING_TOOL_WAITING, "{}"));
    truth_check_reply(verdict, approval_kit_reply(), post_hex);
    CHECK(test, approval_kit_tool(test, POSTING_TOOL_ALERTS, "{}"));
    truth_check_reply(verdict, approval_kit_reply(), post_hex);
    CHECK(test, approval_kit_tool(test, POSTING_TOOL_WAITING_ALL, "{}"));
    truth_merge(verdict, truth_group_claims_approve(approval_kit_reply(), post_hex), false);
    (void)snprintf(args, sizeof args, "{\"post_id\":\"%s\"}", post_hex);
    CHECK(test, approval_kit_tool(test, POSTING_TOOL_SHOW, args));
    truth_merge(verdict, truth_show_claims_approve(approval_kit_reply()),
                truth_show_claims_refuses(approval_kit_reply()));
}

static void truth_check_post(ctest_t *test, const char *post_hex, bool check_notice, bool check_last) {
    truth_verdict verdict = {0};
    bool taken;
    truth_gather_post(test, post_hex, check_last, &verdict);
    if (check_notice) {
        truth_merge(&verdict, truth_notice_claims_approve(truth_notice),
                    truth_notice_claims_refuses(truth_notice));
    }
    if (verdict.says_approve == 0u && verdict.says_refuses == 0u) return;
    taken = truth_try_approve(test, post_hex);
    if (verdict.says_approve != 0u) CHECK(test, taken);
    if (verdict.says_refuses != 0u) CHECK(test, !taken);
}

static void truth_load_notice(ctest_t *test) {
    notices_kit_owner(test);
    CHECK(test, approval_kit_tool(test, NOTICES_TOOL_RULE, "{\"kind\":\"notices\"}"));
    (void)snprintf(truth_notice, sizeof truth_notice, "%s", approval_kit_reply());
}

static void truth_check_week_approves(ctest_t *test, const char *story, const char *own) {
    if (!walk_play(test, story)) return;
    if (!truth_try_approve(test, own)) CHECK(test, truth_try_approve(test, walk_now()->neighbour));
}

static void truth_check_week_refuses(ctest_t *test, const char *story, const char *own) {
    if (!walk_play(test, story)) return;
    if (truth_try_approve(test, own)) CHECK(test, !truth_try_approve(test, walk_now()->neighbour));
}

static void truth_check_week_notice(ctest_t *test, const char *story, const char *own) {
    if (truth_notice_claims_approve(truth_notice)) truth_check_week_approves(test, story, own);
    if (truth_notice_claims_refuses(truth_notice)) truth_check_week_refuses(test, story, own);
}

static void truth_check_story(ctest_t *test, const char *story, bool with_notice, bool with_neighbour) {
    char own[WALK_HEX];
    bool check_notice = with_notice && story[0] != 'W' && story[0] != '2';
    if (!walk_play(test, story)) return;
    (void)snprintf(truth_last_reply, sizeof truth_last_reply, "%s", approval_kit_reply());
    if (with_notice) truth_load_notice(test);
    walk_name_post(own);
    truth_check_post(test, own, check_notice, true);
    if (with_notice && story[0] == 'W') truth_check_week_notice(test, story, own);
    if (!with_neighbour || walk_now()->neighbour[0] == '\0') return;
    if (!walk_play(test, story)) return;
    truth_check_post(test, walk_now()->neighbour, false, false);
}

static void truth_check_list(ctest_t *test, const char *const *stories, size_t count, bool with_notice) {
    for (size_t index = 0u; index < count; index++) {
        truth_check_story(test, stories[index], with_notice, false);
    }
}

static void truth_google_step(ctest_t *test, uint16_t status, const char *body) {
    e2e_answer_spec answer = {.status = status, .exchanged = 1u, .body = body};
    CHECK_EQ_I64(test, e2e_tick_kind(approval_kit_bench(), CHANNELS_CLOCK_TICK, 1u), EVSTEP_DONE);
    CHECK_EQ_I64(test, e2e_tick_channels_only(approval_kit_bench(), 900), EVSTEP_DONE);
    CHECK_EQ_I64(test, e2e_answer_latest_go(approval_kit_bench(), &answer), EVSTEP_DONE);
    e2e_drain_editorial(approval_kit_bench(), 3);
}

static void t_truth_banned_words(ctest_t *test) {
    static const char *const stories[] = {
        "W", "Wl", "Wlq", "Wleq", "Wlfq", "Wlf", "Wle", "Wq",
        "2", "2l", "2lq", "l", "lq", "le", "leq", "3l", "3lq"
    };
    truth_check_list(test, stories, sizeof stories / sizeof stories[0], true);
}

static void t_truth_price_rule(ctest_t *test) {
    static const char *const stories[] = {
        "J", "JF", "lJ", "lJF", "WlJ", "WlJF", "WJeF", "WJ", "WF", "3lJ", "3lJF"
    };
    truth_check_list(test, stories, sizeof stories / sizeof stories[0], true);
}

static void truth_check_refusal(ctest_t *test, const char *story, uint16_t tool) {
    char own[WALK_HEX];
    if (!walk_play(test, story)) return;
    walk_name_post(own);
    if (walk_post_tool(test, tool, tool == POSTING_TOOL_SCHEDULE ? ",\"at\":\"now\"" : "")) return;
    if (truth_show_claims_approve(approval_kit_reply())) CHECK(test, truth_try_approve(test, own));
}

static void t_truth_place_changed(ctest_t *test) {
    static const char *const stories[] = {"hd", "hV", "Zd", "ZV", "hdU"};
    truth_check_list(test, stories, sizeof stories / sizeof stories[0], true);
    for (size_t index = 0u; index < sizeof stories / sizeof stories[0]; index++) {
        truth_check_refusal(test, stories[index], POSTING_TOOL_SCHEDULE);
        truth_check_refusal(test, stories[index], POSTING_TOOL_WITHDRAW);
    }
}

static void t_truth_live_gone_refuses(ctest_t *test) {
    char own[WALK_HEX];
    approval_kit_open(test, 3, 3);
    approval_kit_schedule(test, 3, POSTING_BENCH_START_UTC + 50);
    approval_kit_run_to_call(test);
    approval_kit_answer(test, "{\"name\":\"accounts/100001/locations/200002/localPosts/live41\",\"state\":\"LIVE\"}");
    CHECK(test, approval_kit_post_tool(test, POSTING_TOOL_EDIT, ",\"text\":\"New text after gone\""));
    for (uint32_t turn = 0; turn < 3u; turn++) truth_google_step(test, 404, "{}");
    truth_load_notice(test);
    CHECK(test, !truth_notice_claims_approve(truth_notice));
    CHECK(test, approval_kit_tool(test, POSTING_TOOL_ALERTS, "{}"));
    walk_hex(approval_kit_post()->post_id, own);
    CHECK(test, !truth_post_claims_approve(approval_kit_reply(), own));
    CHECK(test, !approval_kit_approve(test));
}

static void t_truth_neighbours(ctest_t *test) {
    static const char *const acts = "vCDSEVdUIRHmqJF";
    char story[WALK_STORY];
    for (const char *ptr = acts; *ptr != '\0'; ptr++) {
        (void)snprintf(story, sizeof story, "W%c", *ptr);
        truth_check_story(test, story, true, true);
    }
}

static void t_truth_week_pairs_first(ctest_t *test) {
    static const char *const first_acts = "clfxyvbaer";
    static const char *const second_acts = "qJFvba";
    char story[WALK_STORY];
    for (const char *one = first_acts; *one != '\0'; one++) {
        for (const char *two = second_acts; *two != '\0'; two++) {
            (void)snprintf(story, sizeof story, "Wl%c%c", *one, *two);
            truth_check_story(test, story, false, false);
        }
    }
}

static void t_truth_week_pairs_second(ctest_t *test) {
    static const char *const first_acts = "wpmRHPkzCD";
    static const char *const second_acts = "qJF";
    char story[WALK_STORY];
    for (const char *one = first_acts; *one != '\0'; one++) {
        for (const char *two = second_acts; *two != '\0'; two++) {
            (void)snprintf(story, sizeof story, "Wl%c%c", *one, *two);
            truth_check_story(test, story, false, false);
        }
    }
}

CTEST_SUITE("posting_approve_truth",
            {"banned_words", t_truth_banned_words},
            {"price_rule", t_truth_price_rule},
            {"place_changed", t_truth_place_changed},
            {"live_gone_refuses", t_truth_live_gone_refuses},
            {"neighbours", t_truth_neighbours},
            {"week_pairs_first", t_truth_week_pairs_first},
            {"week_pairs_second", t_truth_week_pairs_second})
