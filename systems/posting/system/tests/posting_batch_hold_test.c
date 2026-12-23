#include <stdio.h>
#include <string.h>

#include "ctest/ctest.h"
#include "lib/mod/call/catalog/call_catalog.h"
#include "lib/view/rows/rows.h"
#include "systems/posting/foreign/posting_foreign.h"
#include "systems/posting/system/tests/posting_bench.h"
#include "systems/posting/system/tests/posting_bench_approval.h"

enum { HOLD_HOUR = 3600, HOLD_SATURDAY_20H = 129600, HOLD_SATURDAY_06H = 79200, HOLD_LAST_HOUR = 126000,
       HOLD_PERSON = 7 };

static posting_bench hold_bench;
static unsigned char hold_payload[sizeof(editorial_draft_wanted) + 512u];
static char hold_args[256];
static char hold_reply[4096];
static char hold_first_reply[4096];
static posts_state hold_posts_before;
static uint32_t hold_starts;

static void hold_rule(ctest_t *test, uint8_t enabled) {
    editorial_rule_week_batch rule = {.channel = 1u, .enabled = enabled};
    CHECK_EQ_I64(test, posting_bench_step(&hold_bench, EDITORIAL_RULE_WEEK_BATCH_SET, &rule, sizeof rule), EVSTEP_DONE);
}

static void hold_people(ctest_t *test) {
    editorial_posting_editor_set editor = {.person = HOLD_PERSON, .role = 2u};
    editorial_posting_approver_set approver = {.person = HOLD_PERSON, .enabled = 1u};
    ev_started started = {.starts = 1u};
    CHECK_EQ_I64(test, posting_bench_step(&hold_bench, EV_KIND_STARTED, &started, sizeof started), EVSTEP_DONE);
    CHECK_EQ_I64(test, posting_bench_step(&hold_bench, EDITORIAL_POSTING_EDITOR_SET, &editor, sizeof editor),
                 EVSTEP_DONE);
    CHECK_EQ_I64(test, posting_bench_step(&hold_bench, EDITORIAL_POSTING_APPROVER_SET, &approver, sizeof approver),
                 EVSTEP_DONE);
}

static void hold_rhythm(ctest_t *test, uint32_t lead_s, uint8_t hour, uint8_t limit) {
    editorial_rule_cadence_set rhythm = {.lead_s = lead_s, .max_per_day = limit, .channel = 1, .pref_hour = hour};
    CHECK_EQ_I64(test, posting_bench_step(&hold_bench, EDITORIAL_RULE_CADENCE_SET, &rhythm, sizeof rhythm), EVSTEP_DONE);
}

static void hold_open(ctest_t *test, uint32_t lead_s, uint8_t hour) {
    editorial_rule_zone_set zone = {.std_offset_s = 0, .dst_offset_s = 0};
    evwire_report report;
    CHECK(test, posting_bench_open(&hold_bench, EVWIRE_STRICT, &report));
    hold_starts = 1u;
    hold_people(test);
    CHECK(test, posting_bench_hold_rule(&hold_bench, 1u));
    CHECK_EQ_I64(test, posting_bench_step(&hold_bench, EDITORIAL_RULE_ZONE_SET, &zone, sizeof zone), EVSTEP_DONE);
    hold_rhythm(test, lead_s, hour, 4u);
    CHECK_EQ_I64(test, posting_bench_tick(&hold_bench, 0u), EVSTEP_DONE);
}

static void hold_draft(ctest_t *test, uint32_t num, int64_t start_s) {
    editorial_draft_wanted draft = {.event_start_utc = POSTING_BENCH_START_UTC + start_s, .revision = 1u,
                                    .text_bytes = 4u, .channel = 1u, .brand = 1u, .lang = {'e', 'n'},
                                    .origin = EDITORIAL_ORIGIN_SYSTEM, .actor = EDITORIAL_ORIGIN_SYSTEM};
    posting_bench_id(draft.post_id, 0x10u, num);
    posting_bench_id(draft.event_id, 0x20u, num);
    CHECK(test, posting_bench_hold_event(&hold_bench, draft.event_id, draft.event_start_utc));
    memcpy(hold_payload, &draft, sizeof draft);
    memcpy(hold_payload + sizeof draft, "Text", 4u);
    CHECK_EQ_I64(test, posting_bench_step(&hold_bench, EDITORIAL_DRAFT_WANTED, hold_payload, sizeof draft + 4u),
                 EVSTEP_DONE);
}

static void hold_approve(ctest_t *test, uint32_t num) {
    posting_bench_call call = {.num = num, .rev = 1u, .person = 7u, .actor = EDITORIAL_ORIGIN_PERSON};
    CHECK_EQ_I64(test, posting_bench_approve(&hold_bench, &call), EVSTEP_DONE);
}

static void hold_plan(ctest_t *test, uint32_t num, int64_t due_s) {
    posting_bench_call call = {.num = num, .rev = 1u, .person = 7u, .actor = EDITORIAL_ORIGIN_PERSON,
                               .due_utc = POSTING_BENCH_START_UTC + due_s};
    CHECK_EQ_I64(test, posting_bench_schedule_post(&hold_bench, &call), EVSTEP_DONE);
}

static uint32_t hold_sent_after(ctest_t *test, uint32_t advance_s) {
    CHECK_EQ_I64(test, posting_bench_tick(&hold_bench, advance_s), EVSTEP_DONE);
    return posting_bench_count_kind(&hold_bench, EDITORIAL_PUB_DUE);
}

static const posts_entry *hold_post(uint32_t num) {
    uint8_t post_id[EDITORIAL_ID_BYTES];
    posting_bench_id(post_id, 0x10u, num);
    return posts_find(posting_bench_posts(&hold_bench), post_id);
}

static bool hold_read_reply(void) {
    const posting_bench_record *record = posting_bench_first_kind(&hold_bench, EDITORIAL_CALL_REPLY);
    call_reply reply;
    core_buf_t text;
    memset(hold_reply, 0, sizeof hold_reply);
    if (record == NULL || record->head.len < sizeof reply) return false;
    memcpy(&reply, record->payload, sizeof reply);
    if (!core_buf_init(&text, hold_reply, sizeof hold_reply - 1u)) return false;
    if (rows_render(record->payload + sizeof reply, record->head.len - CALL_REPLY_BYTES, &text) != ROWS_RENDERED) {
        return false;
    }
    hold_reply[text.len] = '\0';
    return reply.is_error == 0;
}

static bool hold_tool(ctest_t *test, uint16_t tool, uint32_t num, const char *more) {
    call_request request = {.ticket = {.conn = 9000u, .person = HOLD_PERSON, .tool = tool, .caller = 1u},
                            .starts = hold_starts, .address = {.system = 1u, .slot = EDITORIAL_SCOPE}};
    int args_len = snprintf(hold_args, sizeof hold_args, "{\"post_id\":\"10%030x\"%s}", num, more);
    request.args_bytes = (uint32_t)args_len;
    memcpy(hold_payload, &request, sizeof request);
    memcpy(hold_payload + sizeof request, hold_args, (size_t)args_len);
    CHECK_EQ_I64(test, posting_bench_routed(&hold_bench, POSTING_FOREIGN_CALL_REQUEST_7, hold_payload,
                                            (uint32_t)sizeof request + (uint32_t)args_len), EVSTEP_DONE);
    return hold_read_reply();
}

static void hold_tool_approve(ctest_t *test, uint32_t num) {
    char more[96];
    const char *shown = NULL;
    CHECK(test, hold_tool(test, POSTING_TOOL_SHOW, num, ""));
    shown = strstr(hold_reply, "content_hash: ");
    CHECK(test, shown != NULL);
    (void)snprintf(more, sizeof more, ",\"content_hash\":\"%.64s\"", shown == NULL ? "" : shown + 14);
    CHECK(test, hold_tool(test, POSTING_TOOL_APPROVE, num, more));
}

static void hold_expect_words(ctest_t *test, const char *words) {
    CHECK(test, strstr(hold_reply, words) != NULL);
}

static uint32_t hold_planned(void) {
    return posting_bench_count_kind(&hold_bench, EDITORIAL_POST_SCHEDULED);
}

static void hold_expect_state(ctest_t *test, uint32_t num, uint8_t state) {
    CHECK_EQ_U64(test, hold_post(num)->state, state);
}

static uint32_t hold_alert_left_out(void) {
    const posting_alerts_state *alerts = posting_bench_alerts(&hold_bench);
    for (uint32_t slot = 0u; slot < POSTING_ALERTS_CAP; slot++) {
        const posting_alert_record *record = &alerts->records[slot];
        if (record->active != 0u && record->kind == POSTING_ALERT_WEEK_BATCH_INCOMPLETE) return record->left_out;
    }
    return 0u;
}

static void hold_two_with_one_held(ctest_t *test) {
    hold_open(test, HOLD_HOUR, 6u);
    hold_rule(test, 1u);
    hold_draft(test, 1u, HOLD_SATURDAY_20H);
    hold_draft(test, 2u, HOLD_SATURDAY_20H);
    hold_tool_approve(test, 1u);
    hold_expect_words(test, "held for the week's batch: 1 of 2 approved, goes out at the latest on Saturday, 16 January 2027"
                            " at 19:00");
}

static void t_hold_no_time_stays_held(ctest_t *test) {
    hold_two_with_one_held(test);
    CHECK(test, hold_tool(test, POSTING_TOOL_SCHEDULE, 1u, ""));
    hold_expect_words(test, "Nothing changed: this post stays held for the week's batch: 1 of 2 approved, goes out at the"
                            " latest on Saturday, 16 January 2027 at 19:00.");
    memcpy(hold_first_reply, hold_reply, sizeof hold_reply);
    CHECK(test, hold_tool(test, POSTING_TOOL_SCHEDULE, 1u, ""));
    CHECK_EQ_STR(test, hold_reply, hold_first_reply);
    CHECK_EQ_U64(test, posting_bench_count_kind(&hold_bench, EDITORIAL_SCHEDULE_WANTED), 0);
    CHECK_EQ_U64(test, hold_planned(), 0);
    hold_expect_state(test, 1u, EDITORIAL_POST_APPROVED_STATE);
    CHECK_EQ_U64(test, hold_sent_after(test, HOLD_HOUR), 0);
}

static void t_hold_last_approval_plans_the_held_post_once(ctest_t *test) {
    hold_two_with_one_held(test);
    CHECK(test, hold_tool(test, POSTING_TOOL_SCHEDULE, 1u, ""));
    hold_tool_approve(test, 2u);
    hold_expect_words(test, "planned for Saturday, 16 January 2027 at 06:00");
    CHECK_EQ_U64(test, hold_planned(), 2);
    CHECK_EQ_I64(test, hold_post(1u)->due_utc, POSTING_BENCH_START_UTC + HOLD_SATURDAY_06H);
    CHECK_EQ_U64(test, hold_sent_after(test, HOLD_SATURDAY_06H - 1u), 0);
    CHECK_EQ_U64(test, hold_planned(), 0);
    CHECK_EQ_U64(test, hold_sent_after(test, 1u), 2);
    CHECK_EQ_U64(test, hold_sent_after(test, HOLD_HOUR), 0);
}

static void t_hold_last_withdrawal_plans_the_held_post_once(ctest_t *test) {
    hold_two_with_one_held(test);
    CHECK(test, hold_tool(test, POSTING_TOOL_SCHEDULE, 1u, ""));
    CHECK(test, hold_tool(test, POSTING_TOOL_WITHDRAW, 2u, ""));
    CHECK_EQ_U64(test, hold_planned(), 1);
    CHECK_EQ_U64(test, hold_sent_after(test, HOLD_SATURDAY_06H), 1);
    CHECK_EQ_U64(test, hold_sent_after(test, HOLD_HOUR), 0);
}

static void t_hold_now_leaves_the_batch(ctest_t *test) {
    hold_two_with_one_held(test);
    hold_draft(test, 3u, HOLD_SATURDAY_20H);
    hold_tool_approve(test, 3u);
    CHECK(test, hold_tool(test, POSTING_TOOL_SCHEDULE, 1u, ",\"at\":\"now\""));
    hold_expect_words(test, "It leaves the week's batch; the other approved posts of that week still wait.");
    CHECK_EQ_U64(test, hold_sent_after(test, 1u), 1);
    hold_expect_state(test, 3u, EDITORIAL_POST_APPROVED_STATE);
    CHECK_EQ_U64(test, hold_sent_after(test, HOLD_HOUR), 0);
    hold_tool_approve(test, 2u);
    CHECK_EQ_U64(test, hold_planned(), 2);
    CHECK_EQ_U64(test, hold_sent_after(test, HOLD_SATURDAY_06H), 2);
}

static void t_hold_now_before_the_release_sends_once(ctest_t *test) {
    hold_two_with_one_held(test);
    CHECK(test, hold_tool(test, POSTING_TOOL_SCHEDULE, 1u, ",\"at\":\"now\""));
    CHECK_EQ_U64(test, hold_planned(), 1);
    hold_tool_approve(test, 2u);
    CHECK_EQ_U64(test, hold_planned(), 1);
    CHECK_EQ_I64(test, hold_post(1u)->due_utc, POSTING_BENCH_START_UTC);
    CHECK_EQ_U64(test, hold_sent_after(test, 1u), 1);
    CHECK_EQ_U64(test, hold_sent_after(test, HOLD_SATURDAY_06H), 1);
}

static void t_hold_now_after_the_release_sends_once(ctest_t *test) {
    hold_two_with_one_held(test);
    hold_tool_approve(test, 2u);
    CHECK_EQ_U64(test, hold_planned(), 2);
    CHECK(test, hold_tool(test, POSTING_TOOL_SCHEDULE, 1u, ",\"at\":\"now\""));
    CHECK_EQ_U64(test, hold_planned(), 1);
    CHECK_EQ_U64(test, hold_sent_after(test, 1u), 1);
    CHECK_EQ_U64(test, hold_sent_after(test, HOLD_SATURDAY_06H), 1);
}

static void t_hold_batch_time_keeps_the_daily_limit(ctest_t *test) {
    hold_two_with_one_held(test);
    hold_rhythm(test, HOLD_HOUR, 6u, 1u);
    hold_draft(test, 3u, HOLD_SATURDAY_20H);
    hold_tool_approve(test, 3u);
    CHECK_EQ_U64(test, hold_sent_after(test, HOLD_LAST_HOUR - 1u), 0);
    CHECK_EQ_U64(test, hold_planned(), 0);
    CHECK_EQ_I64(test, posting_bench_tick(&hold_bench, 1u), EVSTEP_DONE);
    CHECK_EQ_U64(test, hold_planned(), 1);
    CHECK_EQ_U64(test, hold_alert_left_out(), 2);
    CHECK_EQ_U64(test, hold_sent_after(test, 1u), 1);
    CHECK_EQ_U64(test, hold_sent_after(test, HOLD_HOUR), 0);
    hold_expect_state(test, 3u, EDITORIAL_POST_APPROVED_STATE);
}

static void t_hold_batch_time_skips_a_started_event(ctest_t *test) {
    hold_open(test, 0u, 6u);
    hold_rule(test, 1u);
    hold_draft(test, 1u, HOLD_HOUR);
    hold_draft(test, 2u, HOLD_HOUR);
    hold_tool_approve(test, 1u);
    CHECK_EQ_U64(test, hold_sent_after(test, HOLD_HOUR), 0);
    CHECK_EQ_U64(test, hold_planned(), 0);
    CHECK_EQ_U64(test, posting_bench_count_kind(&hold_bench, EDITORIAL_WEEK_BATCH_RELEASED), 1);
    CHECK_EQ_U64(test, hold_alert_left_out(), 2);
    hold_expect_state(test, 1u, EDITORIAL_POST_APPROVED_STATE);
    CHECK_EQ_U64(test, hold_sent_after(test, 1u), 0);
}

static void t_hold_restart_keeps_the_hold(ctest_t *test) {
    hold_two_with_one_held(test);
    CHECK(test, hold_tool(test, POSTING_TOOL_SCHEDULE, 1u, ""));
    hold_posts_before = *posting_bench_posts(&hold_bench);
    CHECK(test, posting_bench_restart(&hold_bench));
    hold_starts = 3u;
    CHECK_EQ_MEM(test, posting_bench_posts(&hold_bench), sizeof hold_posts_before, &hold_posts_before,
                 sizeof hold_posts_before);
    CHECK_EQ_U64(test, hold_sent_after(test, HOLD_HOUR), 0);
    hold_tool_approve(test, 2u);
    CHECK_EQ_U64(test, hold_planned(), 2);
}

static void t_hold_rule_on_keeps_a_planned_time(ctest_t *test) {
    hold_open(test, HOLD_HOUR, 6u);
    hold_draft(test, 1u, HOLD_SATURDAY_20H);
    hold_draft(test, 2u, HOLD_SATURDAY_20H);
    hold_approve(test, 1u);
    hold_plan(test, 1u, 600);
    hold_rule(test, 1u);
    CHECK_EQ_I64(test, hold_post(1u)->due_utc, POSTING_BENCH_START_UTC + 600);
    CHECK_EQ_U64(test, hold_sent_after(test, 599u), 0);
    CHECK_EQ_U64(test, hold_sent_after(test, 1u), 1);
}

static void t_hold_rule_off_sends_nothing_by_itself(ctest_t *test) {
    hold_two_with_one_held(test);
    hold_draft(test, 3u, HOLD_SATURDAY_20H);
    hold_approve(test, 3u);
    hold_plan(test, 3u, 600);
    hold_rule(test, 0u);
    CHECK_EQ_U64(test, hold_planned(), 0);
    hold_expect_state(test, 1u, EDITORIAL_POST_APPROVED_STATE);
    CHECK_EQ_U64(test, hold_sent_after(test, 599u), 0);
    CHECK_EQ_U64(test, hold_sent_after(test, 1u), 1);
    CHECK_EQ_U64(test, hold_sent_after(test, HOLD_LAST_HOUR), 0);
}

static void t_hold_late_approval_is_not_sent(ctest_t *test) {
    hold_open(test, HOLD_HOUR, 6u);
    hold_rule(test, 1u);
    hold_draft(test, 1u, 2 * HOLD_HOUR);
    CHECK_EQ_U64(test, hold_sent_after(test, HOLD_HOUR + 60u), 0);
    hold_tool_approve(test, 1u);
    hold_expect_words(test, "not planned: the week's batch is over and no free time is left before the start; to send it now,"
                            " call schedule with at \"now\"");
    CHECK_EQ_U64(test, hold_planned(), 0);
    hold_expect_state(test, 1u, EDITORIAL_POST_APPROVED_STATE);
    CHECK_EQ_U64(test, hold_sent_after(test, 1u), 0);
    CHECK(test, hold_tool(test, POSTING_TOOL_SCHEDULE, 1u, ",\"at\":\"now\""));
    CHECK_EQ_U64(test, hold_sent_after(test, 1u), 1);
}

static void t_hold_late_approval_gets_the_next_free_time(ctest_t *test) {
    hold_open(test, 48u * HOLD_HOUR, 6u);
    hold_rule(test, 1u);
    hold_draft(test, 1u, HOLD_SATURDAY_20H);
    hold_tool_approve(test, 1u);
    hold_expect_words(test, "planned for Saturday, 16 January 2027 at 06:00");
    hold_expect_state(test, 1u, EDITORIAL_POST_SCHEDULED_STATE);
    CHECK_EQ_I64(test, hold_post(1u)->due_utc, POSTING_BENCH_START_UTC + HOLD_SATURDAY_06H);
    CHECK_EQ_U64(test, hold_sent_after(test, 1u), 0);
}

CTEST_SUITE("posting_batch_hold",
            {"no_time_stays_held", t_hold_no_time_stays_held},
            {"last_approval_plans_the_held_post_once", t_hold_last_approval_plans_the_held_post_once},
            {"last_withdrawal_plans_the_held_post_once", t_hold_last_withdrawal_plans_the_held_post_once},
            {"now_leaves_the_batch", t_hold_now_leaves_the_batch},
            {"now_before_the_release_sends_once", t_hold_now_before_the_release_sends_once},
            {"now_after_the_release_sends_once", t_hold_now_after_the_release_sends_once},
            {"batch_time_keeps_the_daily_limit", t_hold_batch_time_keeps_the_daily_limit},
            {"batch_time_skips_a_started_event", t_hold_batch_time_skips_a_started_event},
            {"restart_keeps_the_hold", t_hold_restart_keeps_the_hold},
            {"rule_on_keeps_a_planned_time", t_hold_rule_on_keeps_a_planned_time},
            {"rule_off_sends_nothing_by_itself", t_hold_rule_off_sends_nothing_by_itself},
            {"late_approval_is_not_sent", t_hold_late_approval_is_not_sent},
            {"late_approval_gets_the_next_free_time", t_hold_late_approval_gets_the_next_free_time})
