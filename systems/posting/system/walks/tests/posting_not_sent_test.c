#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "ctest/ctest.h"
#include "systems/posting/editorial/posting_facts/posting_facts.h"
#include "systems/posting/system/walks/tests/posting_walk_rules.h"

enum {
    NOT_SENT_LINE = 1024,
    NOT_SENT_ALERT = 4096,
    NOT_SENT_ROW = 4096,
    NOT_SENT_IDS = 32
};

static const char NOT_SENT_TWO_ACTS[] = "clfxyvbaerwpCDTSYtjigo";
static const char NOT_SENT_CASE_A_REASON[] = "a person reported that it was not posted";
static const char NOT_SENT_CASE_A_WAIT_DO[] =
    "look at it with show, then withdraw it, call edit, approve it and schedule it again; or only withdraw it";
static const char NOT_SENT_CASE_A_SHOW_DO[] =
    "withdraw it, call edit, approve it and schedule it again; or only withdraw it";

static char not_sent_alert_reply[NOT_SENT_ALERT];
static char not_sent_wait_reply[NOT_SENT_ROW];
typedef struct not_sent_row {
    char post_id[WALK_HEX];
    uint8_t is_post;
    uint8_t is_stale;
    uint8_t reserved[6];
} not_sent_row;

static not_sent_row not_sent_rows[NOT_SENT_IDS];
static char not_sent_line[NOT_SENT_LINE];
static char not_sent_want[NOT_SENT_LINE];
static char not_sent_reason_a[256];
static char not_sent_reason_b[256];
static char not_sent_do_a[512];
static char not_sent_do_b[512];
static char not_sent_show_line[256];
static char not_sent_group_line[160];

static uint32_t not_sent_count_substr(const char *haystack, const char *needle) {
    uint32_t count = 0u;
    size_t len = strlen(needle);
    const char *cursor = haystack;
    while (len > 0u && (cursor = strstr(cursor, needle)) != NULL) {
        count += 1u;
        cursor += len;
    }
    return count;
}

static uint64_t not_sent_group_count(const char *reply, const char *label) {
    char needle[64];
    const char *found;
    (void)snprintf(needle, sizeof needle, "%s count=", label);
    found = strstr(reply, needle);
    return found == NULL ? 0u : strtoull(found + strlen(needle), NULL, 10);
}

typedef struct not_sent_span {
    const char *start_mark;
    const char *end_mark;
    char *out;
    size_t cap;
} not_sent_span;

static bool not_sent_extract_between(const char *text, const not_sent_span *span) {
    const char *start = strstr(text, span->start_mark);
    const char *end;
    size_t len;
    if (start == NULL) return false;
    start += strlen(span->start_mark);
    end = strstr(start, span->end_mark);
    if (end == NULL) return false;
    len = (size_t)(end - start);
    if (len + 1u > span->cap) return false;
    memcpy(span->out, start, len);
    span->out[len] = '\0';
    return true;
}

static void not_sent_check_case_a_waiting(ctest_t *test, const char *post_hex) {
    const char *start;
    const char *end;
    size_t len;
    CHECK(test, approval_kit_tool(test, POSTING_TOOL_WAITING, "{}"));
    CHECK(test, approval_kit_says("waiting: 1\n"));
    start = strstr(approval_kit_reply(), "post ");
    CHECK(test, start != NULL);
    if (start == NULL) return;
    end = strchr(start, '\n');
    len = end == NULL ? strlen(start) : (size_t)(end - start);
    if (len >= sizeof not_sent_line) len = sizeof not_sent_line - 1u;
    memcpy(not_sent_line, start, len);
    not_sent_line[len] = '\0';
    (void)snprintf(not_sent_want, sizeof not_sent_want,
                   "post %s rev=1 ch=1 state=scheduled reason=%s action=withdraw post_id=%s do=%s"
                   " channel_name=chan date=2027-01-15 12:00 title=Winter Show",
                   post_hex, NOT_SENT_CASE_A_REASON, post_hex, NOT_SENT_CASE_A_WAIT_DO);
    CHECK_EQ_STR(test, not_sent_line, not_sent_want);
}

static void not_sent_t_case_a_person_not_posted(ctest_t *test) {
    char post_hex[WALK_HEX];
    CHECK(test, walk_play(test, "x"));
    CHECK(test, walk_take_first(test));
    walk_name_post(post_hex);
    not_sent_check_case_a_waiting(test, post_hex);
    CHECK(test, approval_kit_tool(test, POSTING_TOOL_WAITING_ALL, "{}"));
    (void)snprintf(not_sent_group_line, sizeof not_sent_group_line, "posts_not_sent count=1 oldest_age_s=");
    CHECK(test, approval_kit_says(not_sent_group_line));
    (void)snprintf(not_sent_group_line, sizeof not_sent_group_line, " action=show post_id=%s\n", post_hex);
    CHECK(test, approval_kit_says(not_sent_group_line));
    CHECK(test, approval_kit_tool(test, POSTING_TOOL_ALERTS, "{}"));
    CHECK(test, approval_kit_says("alerts: 0 "));
    CHECK(test, walk_post_tool(test, POSTING_TOOL_SHOW, ""));
    (void)snprintf(not_sent_show_line, sizeof not_sent_show_line, "not sent: %s\n", NOT_SENT_CASE_A_REASON);
    CHECK_EQ_U64(test, not_sent_count_substr(approval_kit_reply(), not_sent_show_line), 1u);
    (void)snprintf(not_sent_show_line, sizeof not_sent_show_line, "do: %s\n", NOT_SENT_CASE_A_SHOW_DO);
    CHECK_EQ_U64(test, not_sent_count_substr(approval_kit_reply(), not_sent_show_line), 1u);
}

static void not_sent_t_case_b_refused_correction(ctest_t *test) {
    const not_sent_span alert_why = {" reason=", " first_utc=", not_sent_reason_a, sizeof not_sent_reason_a};
    const not_sent_span wait_why = {" reason=", " action=", not_sent_reason_b, sizeof not_sent_reason_b};
    const not_sent_span alert_do = {" do=", " message=", not_sent_do_a, sizeof not_sent_do_a};
    const not_sent_span wait_do = {" do=", " channel_name=", not_sent_do_b, sizeof not_sent_do_b};
    CHECK(test, walk_play(test, "leapf"));
    CHECK(test, approval_kit_tool(test, POSTING_TOOL_ALERTS, "{}"));
    (void)snprintf(not_sent_alert_reply, sizeof not_sent_alert_reply, "%s", approval_kit_reply());
    CHECK(test, approval_kit_tool(test, POSTING_TOOL_WAITING, "{}"));
    (void)snprintf(not_sent_wait_reply, sizeof not_sent_wait_reply, "%s", approval_kit_reply());
    CHECK(test, not_sent_extract_between(not_sent_alert_reply, &alert_why));
    CHECK(test, not_sent_extract_between(not_sent_wait_reply, &wait_why));
    CHECK_EQ_STR(test, not_sent_reason_b, not_sent_reason_a);
    CHECK(test, not_sent_extract_between(not_sent_alert_reply, &alert_do));
    CHECK(test, not_sent_extract_between(not_sent_wait_reply, &wait_do));
    CHECK_EQ_STR(test, not_sent_do_b, not_sent_do_a);
    CHECK(test, approval_kit_tool(test, POSTING_TOOL_WAITING_ALL, "{}"));
    CHECK_EQ_U64(test, not_sent_group_count(approval_kit_reply(), "posts_not_sent"), 1u);
    CHECK(test, walk_post_tool(test, POSTING_TOOL_SHOW, ""));
    CHECK_EQ_U64(test, not_sent_count_substr(approval_kit_reply(), not_sent_reason_b), 1u);
    CHECK_EQ_U64(test, not_sent_count_substr(approval_kit_reply(), "not sent:"), 0u);
}

static void not_sent_check_last_reason(ctest_t *test, const char *story, const char *group, const char *reason) {
    CHECK(test, walk_play(test, story));
    CHECK(test, walk_take_first(test));
    CHECK(test, approval_kit_tool(test, POSTING_TOOL_WAITING_ALL, "{}"));
    CHECK_EQ_U64(test, not_sent_group_count(approval_kit_reply(), group), 1u);
    CHECK(test, approval_kit_tool(test, POSTING_TOOL_WAITING, "{}"));
    CHECK(test, approval_kit_says("waiting: 1\n") && approval_kit_says(reason));
    CHECK_EQ_U64(test, not_sent_count_substr(approval_kit_reply(), "refused"), 0u);
}

static void not_sent_t_reason_is_of_the_last_send(ctest_t *test) {
    char first[EDITORIAL_ID_BYTES * 2 + 16] = {0};
    const not_sent_span named = {" pub_id=", " do=", first, sizeof first};
    not_sent_check_last_reason(test, "leapfeapx", "held_back", " reason=the change did not arrive; ");
    not_sent_check_last_reason(test, "leapfwleapx", "posts_not_sent", " reason=a person reported that it was not posted ");
    CHECK(test, walk_post_tool(test, POSTING_TOOL_SHOW, "") && !approval_kit_says("refused: "));
    CHECK(test, walk_play(test, "leapfeapf"));
    CHECK(test, approval_kit_tool(test, POSTING_TOOL_WAITING, "{}"));
    CHECK(test, approval_kit_says("waiting: 1\n") && approval_kit_says(" rev=3 "));
    CHECK(test, not_sent_extract_between(approval_kit_reply(), &named));
    CHECK(test, walk_post_tool(test, POSTING_TOOL_SHOW, ""));
    (void)snprintf(not_sent_want, sizeof not_sent_want, "pub %s rev=3 ", first);
    CHECK(test, approval_kit_says(not_sent_want));
}

static void not_sent_check_story_group(ctest_t *test, const char *story, bool take_first, const char *group) {
    CHECK(test, walk_play(test, story));
    if (take_first) CHECK(test, walk_take_first(test));
    CHECK(test, approval_kit_tool(test, POSTING_TOOL_WAITING_ALL, "{}"));
    CHECK_EQ_U64(test, not_sent_group_count(approval_kit_reply(), group), 1u);
    CHECK_EQ_U64(test, not_sent_group_count(approval_kit_reply(), "posts_not_sent"), 0u);
}

static void not_sent_t_existing_groups_stay(ctest_t *test) {
    not_sent_check_story_group(test, "leaf", false, "posts_failed");
    not_sent_check_story_group(test, "f", false, "posts_failed");
    not_sent_check_story_group(test, "leax", true, "held_back");
    not_sent_check_story_group(test, "leapx", true, "held_back");
}

static void not_sent_step_clears_group(ctest_t *test, char letter) {
    CHECK(test, walk_act(test, letter));
    CHECK(test, approval_kit_tool(test, POSTING_TOOL_WAITING_ALL, "{}"));
    CHECK_EQ_U64(test, not_sent_group_count(approval_kit_reply(), "posts_not_sent"), 0u);
}

static void not_sent_check_lists_empty(ctest_t *test, bool check_alerts) {
    CHECK(test, approval_kit_tool(test, POSTING_TOOL_WAITING, "{}"));
    CHECK(test, approval_kit_says("waiting: 0\n"));
    if (!check_alerts) return;
    CHECK(test, approval_kit_tool(test, POSTING_TOOL_ALERTS, "{}"));
    CHECK(test, approval_kit_says("alerts: 0 "));
}

static void not_sent_t_way_out_and_withdraw_only(ctest_t *test) {
    CHECK(test, walk_play(test, "x"));
    CHECK(test, walk_take_first(test));
    not_sent_step_clears_group(test, 'w');
    not_sent_step_clears_group(test, 'e');
    not_sent_step_clears_group(test, 'a');
    not_sent_step_clears_group(test, 'p');
    not_sent_check_lists_empty(test, false);
    CHECK(test, walk_play(test, "x"));
    CHECK(test, walk_take_first(test));
    CHECK(test, walk_act(test, 'w'));
    not_sent_check_lists_empty(test, true);
}

static void not_sent_set_channel_enabled(ctest_t *test, uint8_t enabled) {
    static const char name[] = "chan";
    unsigned char room[sizeof(editorial_channel_set) + sizeof name - 1u] = {0};
    const editorial_channel_set item = {
        .channel = 1u, .mode = EDITORIAL_MODE_API, .enabled = enabled,
        .lang_count = 1u, .name_bytes = sizeof name - 1u};
    memcpy(room, &item, sizeof item);
    memcpy(room + sizeof item, name, sizeof name - 1u);
    CHECK_EQ_I64(test, posting_bench_step(approval_kit_bench(), EDITORIAL_CHANNEL_SET, room, sizeof room),
                 EVSTEP_DONE);
}

static void not_sent_check_once_in_group(ctest_t *test, const char *group_name, uint64_t expected_wait) {
    CHECK(test, approval_kit_tool(test, POSTING_TOOL_WAITING, "{}"));
    CHECK(test, approval_kit_says(expected_wait == 0u ? "waiting: 0\n" : "waiting: 1\n"));
    CHECK(test, approval_kit_tool(test, POSTING_TOOL_WAITING_ALL, "{}"));
    if (group_name != NULL) CHECK_EQ_U64(test, not_sent_group_count(approval_kit_reply(), group_name), 1u);
    if (group_name == NULL || strcmp(group_name, "posts_not_sent") != 0) {
        CHECK_EQ_U64(test, not_sent_group_count(approval_kit_reply(), "posts_not_sent"), 0u);
    }
}

static void not_sent_check_after_act(ctest_t *test, char act, const char *group_name, uint64_t expected_wait) {
    CHECK(test, walk_play(test, "x"));
    CHECK(test, walk_take_first(test));
    if (act != '\0') CHECK(test, walk_act(test, act));
    else not_sent_set_channel_enabled(test, 0u);
    not_sent_check_once_in_group(test, group_name, expected_wait);
}

static void not_sent_t_changes_after_case_a(ctest_t *test) {
    not_sent_check_after_act(test, 'T', NULL, 0u);
    not_sent_check_after_act(test, 'k', NULL, 0u);
    not_sent_check_after_act(test, 'z', NULL, 0u);
    not_sent_check_after_act(test, 'd', "posts_not_sent", 1u);
    not_sent_check_after_act(test, '\0', "posts_not_sent", 1u);
}

static const char *not_sent_line_post_id(const char *cursor, const char *end) {
    const char *post_at = NULL;
    if (strncmp(cursor, "post ", 5u) == 0) return cursor + 5u;
    if (strncmp(cursor, "pub ", 4u) != 0) return NULL;
    post_at = strstr(cursor, " post=");
    if (post_at == NULL || (end != NULL && post_at >= end)) return NULL;
    return post_at + 6u;
}

static void not_sent_record_row(const char *cursor, const char *end, const char *post_at, not_sent_row *out) {
    bool is_post = strncmp(cursor, "post ", 5u) == 0;
    const char *stale = strstr(cursor, " state=stale ");
    memcpy(out->post_id, post_at, WALK_HEX - 1u);
    out->post_id[WALK_HEX - 1u] = '\0';
    out->is_post = is_post ? 1u : 0u;
    out->is_stale = is_post && stale != NULL && (end == NULL || stale < end) ? 1u : 0u;
}

static uint32_t not_sent_collect_wait_ids(const char *reply) {
    uint32_t count = 0u;
    const char *cursor = reply;
    while (*cursor != '\0' && count < NOT_SENT_IDS) {
        const char *end = strchr(cursor, '\n');
        const char *post_at = not_sent_line_post_id(cursor, end);
        if (post_at != NULL && (end == NULL || (size_t)(end - post_at) >= WALK_HEX - 1u)) {
            not_sent_record_row(cursor, end, post_at, &not_sent_rows[count]);
            count += 1u;
        }
        if (end == NULL) break;
        cursor = end + 1u;
    }
    return count;
}

static bool not_sent_is_stale_pair(const not_sent_row *rows, uint32_t seen_count, const char *post_id) {
    uint32_t stale_posts = 0u;
    uint32_t pubs = 0u;
    uint32_t total = 0u;
    for (uint32_t idx = 0u; idx < seen_count; idx++) {
        if (strcmp(rows[idx].post_id, post_id) != 0) continue;
        total += 1u;
        if (rows[idx].is_post != 0u && rows[idx].is_stale != 0u) stale_posts += 1u;
        else if (rows[idx].is_post == 0u) pubs += 1u;
    }
    return total == 2u && stale_posts == 1u && pubs == 1u;
}

static void not_sent_check_rows_unique(ctest_t *test, uint32_t seen_count, bool allow_stale_pair) {
    for (uint32_t first = 0u; first < seen_count; first++) {
        for (uint32_t second = first + 1u; second < seen_count; second++) {
            if (strcmp(not_sent_rows[first].post_id, not_sent_rows[second].post_id) != 0) continue;
            CHECK(test, allow_stale_pair &&
                            not_sent_is_stale_pair(not_sent_rows, seen_count, not_sent_rows[first].post_id));
        }
    }
}

static void not_sent_check_current_story(ctest_t *test, bool allow_stale_pair) {
    posting_bench *bench = approval_kit_bench();
    const posts_state *posts = posting_bench_posts(bench);
    posting_view_facts facts = {
        .posts = posts, .pubs = posting_bench_pubs(bench), .drafting = posting_bench_drafting(bench),
        .alerts = posting_bench_alerts(bench), .marks = posting_bench_marks(bench),
        .content = posting_bench_content(bench), .rules = posting_bench_rules(bench),
        .schedule = posting_bench_schedule(bench), .now_utc = walk_clock()};
    uint32_t seen_count;
    CHECK(test, approval_kit_tool(test, POSTING_TOOL_WAITING, "{}"));
    seen_count = not_sent_collect_wait_ids(approval_kit_reply());
    not_sent_check_rows_unique(test, seen_count, allow_stale_pair);
    for (uint32_t slot = 0u; slot < posts->count; slot++) {
        char post_hex[WALK_HEX];
        uint32_t hits = 0u;
        if (!posting_facts_not_sent(&facts, &posts->entries[slot])) continue;
        walk_hex(posts->entries[slot].post_id, post_hex);
        for (uint32_t idx = 0u; idx < seen_count; idx++) {
            if (strcmp(not_sent_rows[idx].post_id, post_hex) == 0) hits += 1u;
        }
        CHECK_EQ_U64(test, hits, 1u);
    }
}

static void not_sent_check_walk_from(ctest_t *test, const char *start, const char *acts) {
    char story[WALK_STORY];
    if (walk_play(test, start)) not_sent_check_current_story(test, false);
    for (const char *act = acts; *act != '\0'; act++) {
        (void)snprintf(story, sizeof story, "%s%c", start, *act);
        if (walk_play(test, story)) not_sent_check_current_story(test, false);
    }
}

static void not_sent_t_stories_two_live(ctest_t *test) {
    not_sent_check_walk_from(test, "2nltt", NOT_SENT_TWO_ACTS);
}

static void not_sent_t_stories_two_corrected(ctest_t *test) {
    not_sent_check_walk_from(test, "2nltteal", NOT_SENT_TWO_ACTS);
}

static void not_sent_t_stories_two_weeks(ctest_t *test) {
    not_sent_check_walk_from(test, "2QtNBlt", NOT_SENT_TWO_ACTS);
}

static void not_sent_t_stories_out(ctest_t *test) {
    static const char *const OUT_STORIES[] = {"nTdl", "ncdl", "nOdl", "nTdOf", "nTdOx", "nleaxd", "nlead", "nd",
                                              "QplwledN"};
    for (size_t idx = 0u; idx < sizeof OUT_STORIES / sizeof OUT_STORIES[0]; idx++) {
        bool stale_pair = strcmp(OUT_STORIES[idx], "nTdOf") == 0 || strcmp(OUT_STORIES[idx], "nTdOx") == 0;
        if (walk_play(test, OUT_STORIES[idx])) not_sent_check_current_story(test, stale_pair);
    }
}

static void not_sent_t_stale_pair_rules(ctest_t *test) {
    static const not_sent_row stale_and_pub[2] = {{.post_id = "aa", .is_post = 1u, .is_stale = 1u},
                                                  {.post_id = "aa", .is_post = 0u, .is_stale = 0u}};
    static const not_sent_row two_pubs[2] = {{.post_id = "aa", .is_post = 0u, .is_stale = 0u},
                                             {.post_id = "aa", .is_post = 0u, .is_stale = 0u}};
    static const not_sent_row two_stale[2] = {{.post_id = "aa", .is_post = 1u, .is_stale = 1u},
                                              {.post_id = "aa", .is_post = 1u, .is_stale = 1u}};
    static const not_sent_row other_and_pub[2] = {{.post_id = "aa", .is_post = 1u, .is_stale = 0u},
                                                  {.post_id = "aa", .is_post = 0u, .is_stale = 0u}};
    static const not_sent_row stale_two_pubs[3] = {{.post_id = "aa", .is_post = 1u, .is_stale = 1u},
                                                   {.post_id = "aa", .is_post = 0u, .is_stale = 0u},
                                                   {.post_id = "aa", .is_post = 0u, .is_stale = 0u}};
    CHECK(test, not_sent_is_stale_pair(stale_and_pub, 2u, "aa"));
    CHECK(test, !not_sent_is_stale_pair(two_pubs, 2u, "aa"));
    CHECK(test, !not_sent_is_stale_pair(two_stale, 2u, "aa"));
    CHECK(test, !not_sent_is_stale_pair(other_and_pub, 2u, "aa"));
    CHECK(test, !not_sent_is_stale_pair(stale_two_pubs, 3u, "aa"));
}

static void not_sent_miss_and_reschedule(ctest_t *test) {
    posting_bench *bench = approval_kit_bench();
    const editorial_missed_limit_set limit = {.limit_s = 600u};
    char more[48];
    int64_t now_utc;
    approval_kit_open(test, 1u, EDITORIAL_CHAN_CAN_EDIT | EDITORIAL_CHAN_CAN_DELETE);
    CHECK_EQ_I64(test, posting_bench_step(bench, EDITORIAL_MISSED_LIMIT_SET, &limit, sizeof limit), EVSTEP_DONE);
    approval_kit_schedule(test, 1u, POSTING_BENCH_START_UTC + 90);
    CHECK_EQ_I64(test, e2e_set_switch(bench, 1u, 0u), EVSTEP_DONE);
    CHECK_EQ_I64(test, e2e_tick_kind(bench, EDITORIAL_CLOCK_TICK, 800u), EVSTEP_DONE);
    CHECK_EQ_I64(test, e2e_set_switch(bench, 1u, 1u), EVSTEP_DONE);
    CHECK_EQ_I64(test, e2e_tick_kind(bench, EDITORIAL_CLOCK_TICK, 1u), EVSTEP_DONE);
    CHECK_EQ_I64(test, e2e_tick_channels(bench, 1u), EVSTEP_DONE);
    e2e_drain_editorial(bench, 3u);
    CHECK_EQ_U64(test, approval_kit_count(EDITORIAL_POST_MISSED), 1u);
    now_utc = walk_clock();
    (void)snprintf(more, sizeof more, ",\"due_utc\":%lld", (long long)now_utc + 600);
    CHECK(test, approval_kit_post_tool(test, POSTING_TOOL_SCHEDULE, more));
}

static void not_sent_answer_due(ctest_t *test, uint16_t status, const char *body) {
    posting_bench *bench = approval_kit_bench();
    outcall_answered answer = {.status = status, .exchanged = 1u, .body_bytes = (uint32_t)strlen(body)};
    unsigned char room[256];
    CHECK_EQ_I64(test, e2e_tick_kind(bench, EDITORIAL_CLOCK_TICK, 610u), EVSTEP_DONE);
    for (uint32_t turn = 0u; turn < 5u; turn++) {
        CHECK_EQ_I64(test, e2e_tick_kind(bench, EDITORIAL_CLOCK_TICK, 2u), EVSTEP_DONE);
        CHECK_EQ_I64(test, e2e_tick_kind(bench, CHANNELS_CLOCK_TICK, 1u), EVSTEP_DONE);
        e2e_drain_editorial(bench, 1u);
    }
    answer.go_seq = e2e_latest_go_seq(bench, 1u);
    CHECK(test, answer.go_seq != 0u);
    memcpy(room, &answer, sizeof answer);
    memcpy(room + sizeof answer, body, answer.body_bytes);
    CHECK_EQ_I64(test, posting_bench_step(bench, CHANNELS_OUTCALL_ANSWERED, room,
                                          (uint32_t)sizeof answer + answer.body_bytes), EVSTEP_DONE);
    e2e_drain_editorial(bench, 3u);
}

static void not_sent_t_missed_rescheduled_flow(ctest_t *test) {
    static const char sent_ok[] =
        "{\"ok\":true,\"result\":{\"message_id\":42,\"chat\":{\"id\":-1009998887776,\"type\":\"channel\"}}}";
    static const char refused[] = "{\"ok\":false,\"error_code\":400,\"description\":\"bad\"}";
    not_sent_miss_and_reschedule(test);
    not_sent_check_lists_empty(test, false);
    CHECK(test, approval_kit_tool(test, POSTING_TOOL_WAITING_ALL, "{}"));
    CHECK_EQ_U64(test, not_sent_group_count(approval_kit_reply(), "posts_not_sent"), 0u);
    CHECK_EQ_U64(test, not_sent_group_count(approval_kit_reply(), "posts_failed"), 0u);
    not_sent_answer_due(test, 200u, sent_ok);
    not_sent_check_lists_empty(test, false);
    not_sent_miss_and_reschedule(test);
    not_sent_answer_due(test, 400u, refused);
    not_sent_check_once_in_group(test, "posts_failed", 1u);
}

CTEST_SUITE("posting_not_sent",
            {"case_a_person_not_posted", not_sent_t_case_a_person_not_posted},
            {"case_b_refused_correction", not_sent_t_case_b_refused_correction},
            {"reason_is_of_the_last_send", not_sent_t_reason_is_of_the_last_send},
            {"existing_groups_stay", not_sent_t_existing_groups_stay},
            {"way_out_and_withdraw_only", not_sent_t_way_out_and_withdraw_only},
            {"changes_after_case_a", not_sent_t_changes_after_case_a},
            {"stale_pair_rules", not_sent_t_stale_pair_rules},
            {"missed_rescheduled_flow", not_sent_t_missed_rescheduled_flow},
            {"stories_two_live", not_sent_t_stories_two_live},
            {"stories_two_corrected", not_sent_t_stories_two_corrected},
            {"stories_two_weeks", not_sent_t_stories_two_weeks},
            {"stories_out", not_sent_t_stories_out})
