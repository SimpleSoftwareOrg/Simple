#include <stdint.h>
#include <stdio.h>
#include <string.h>

#include "ctest/ctest.h"
#include "lib/mod/call/catalog/call_catalog.h"
#include "lib/view/rows/rows.h"
#include "systems/posting/editorial/catalog/editorial_catalog.h"
#include "systems/posting/foreign/posting_foreign.h"
#include "systems/posting/system/tests/posting_e2e_helpers.h"
#include "systems/posting/system/tests/posting_bench_approval.h"

static posting_bench person_bench;
static char person_buf[2048];
static posting_alerts_state person_before;
static unsigned char posting_person_draft_payload[EDITORIAL_DRAFT_WANTED_BYTES + 32];

static void posting_person_reply_copy(void) {
    core_buf_t out_buf;
    person_buf[0] = 0u;
    for (uint32_t idx = person_bench.record_count; idx > 0u; idx--) {
        const posting_bench_record *record = &person_bench.records[idx - 1u];
        if (record->head.kind != EDITORIAL_CALL_REPLY || record->head.len < CALL_REPLY_BYTES) continue;
        (void)core_buf_init(&out_buf, person_buf, sizeof person_buf - 1u);
        if (rows_render(record->payload + CALL_REPLY_BYTES, record->head.len - CALL_REPLY_BYTES,
                        &out_buf) == ROWS_RENDERED) {
            person_buf[out_buf.len] = 0u;
        }
        return;
    }
}

static void posting_person_call_tool(ctest_t *test, uint16_t tool, uint32_t person, const char *args) {
    call_request request;
    size_t args_len = strlen(args);
    uint32_t total = 0;
    memset(&request, 0, sizeof request);
    request.ticket = (call_ticket){.conn = 9000u, .person = person, .tool = tool, .caller = 1u};
    request.starts = 1u;
    request.address = (call_address){.system = 1u, .slot = EDITORIAL_SCOPE};
    request.args_bytes = (uint32_t)args_len;
    memcpy(person_buf, &request, sizeof request);
    memcpy(person_buf + sizeof request, args, args_len);
    total = (uint32_t)(sizeof request + args_len);
    CHECK_EQ_I64(test, posting_bench_routed(&person_bench, POSTING_FOREIGN_CALL_REQUEST_7,
                                            person_buf, total), EVSTEP_DONE);
    posting_person_reply_copy();
}

static void posting_person_send_event(ctest_t *test, uint16_t kind, const void *payload, uint32_t len) {
    CHECK_EQ_I64(test, posting_bench_step(&person_bench, kind, payload, len), EVSTEP_DONE);
}

static void posting_person_setup(ctest_t *test) {
    e2e_chan_spec channel = {.channel = 7u, .mode = 3u, .outcome_class = 4u, .service = 0u, .flags = 0u};
    assist_playbook_set playbook = {.channel = 7u, .name_bytes = 8u};
    assist_desk_site_set site = {.site_id = 23u, .channel = 7u, .flags = 0u};
    editorial_posting_editor_set reader = {.person = 10u, .role = 1u};
    editorial_posting_editor_set editor = {.person = 20u, .role = 2u};
    editorial_posting_approver_set approver = {.person = 20u, .enabled = 1u};
    ev_started started = {.starts = 1u};
    static const char name[] = "desk_pub";
    playbook.playbook_hash[0] = 0x5Au;
    CHECK(test, e2e_open(&person_bench));
    posting_person_send_event(test, EV_KIND_STARTED, &started, sizeof started);
    posting_person_send_event(test, EDITORIAL_POSTING_EDITOR_SET, &reader, sizeof reader);
    posting_person_send_event(test, EDITORIAL_POSTING_EDITOR_SET, &editor, sizeof editor);
    posting_person_send_event(test, EDITORIAL_POSTING_APPROVER_SET, &approver, sizeof approver);
    CHECK_EQ_I64(test, e2e_set_channel(&person_bench, &channel), EVSTEP_DONE);
    memcpy(person_buf, &playbook, sizeof playbook);
    memcpy(person_buf + sizeof playbook, name, 8u);
    posting_person_send_event(test, ASSIST_PLAYBOOK_SET, person_buf, (uint32_t)sizeof playbook + 8u);
    posting_person_send_event(test, ASSIST_DESK_SITE_SET, &site, sizeof site);
}

static void posting_person_stop(ctest_t *test, uint32_t num) {
    e2e_post_spec spec = {.num = num, .channel = 7u, .mode = 3u, .text = "Desk person copy"};
    assist_job_claimed claim = {.lease_seq = 1u, .worker_id = 77u};
    assist_job_reported report = {.lease_seq = 1u, .worker_id = 77u, .channel = 7u, .result = 4u,
                                  .stop_reason = 4u, .submitted = 0u};
    uint8_t pub_id[EDITORIAL_ID_BYTES];
    uint8_t job_id[ASSIST_ID_BYTES];
    spec.due_utc = POSTING_BENCH_START_UTC + person_bench.tick_at_s + 50;
    CHECK_EQ_I64(test, e2e_schedule_to_due(&person_bench, &spec), EVSTEP_DONE);
    CHECK_EQ_I64(test, e2e_tick_kind(&person_bench, ASSIST_CLOCK_TICK, 1u), EVSTEP_DONE);
    e2e_pub_id_of(num, 1u, 7u, pub_id);
    CHECK(test, desk_jobs_job_key(pub_id, job_id));
    memcpy(claim.job_id, job_id, ASSIST_ID_BYTES);
    claim.lease_end_utc = POSTING_BENCH_START_UTC + person_bench.tick_at_s + 1000;
    posting_person_send_event(test, ASSIST_JOB_CLAIMED, &claim, sizeof claim);
    e2e_drain_editorial(&person_bench, 2u);
    memcpy(report.job_id, job_id, ASSIST_ID_BYTES);
    memcpy(report.pub_id, pub_id, ASSIST_ID_BYTES);
    posting_person_send_event(test, ASSIST_JOB_REPORTED, &report, sizeof report);
    e2e_drain_editorial(&person_bench, 2u);
}

static uint32_t posting_person_alert_count(void) {
    const posting_alerts_state *alerts = posting_bench_alerts(&person_bench);
    uint32_t total = 0;
    if (alerts == NULL) return 0;
    for (uint32_t slot = 0; slot < POSTING_ALERTS_CAP; slot++) {
        if (alerts->records[slot].active != 0 && alerts->records[slot].kind == POSTING_ALERT_DESK_STOPPED) total++;
    }
    return total;
}

static const posting_alert_record *posting_person_active_alert(void) {
    const posting_alerts_state *alerts = posting_bench_alerts(&person_bench);
    if (alerts == NULL) return NULL;
    for (uint32_t slot = 0; slot < POSTING_ALERTS_CAP; slot++) {
        if (alerts->records[slot].active != 0 &&
            alerts->records[slot].kind == POSTING_ALERT_DESK_STOPPED) return &alerts->records[slot];
    }
    return NULL;
}

static void posting_person_check_where(ctest_t *test, uint32_t num) {
    char args[80];
    char hex_event[33];
    uint8_t event_id[EDITORIAL_ID_BYTES];
    posting_bench_id(event_id, 0x20u, num);
    (void)snprintf(hex_event, sizeof hex_event,
                   "%02x%02x%02x%02x%02x%02x%02x%02x%02x%02x%02x%02x%02x%02x%02x%02x",
                   event_id[0], event_id[1], event_id[2], event_id[3], event_id[4], event_id[5], event_id[6],
                   event_id[7], event_id[8], event_id[9], event_id[10], event_id[11], event_id[12], event_id[13],
                   event_id[14], event_id[15]);
    (void)snprintf(args, sizeof args, "{\"event_id\":\"%s\"}", hex_event);
    posting_person_call_tool(test, POSTING_TOOL_WHERE, 10u, args);
    CHECK(test, strstr(person_buf, "waits for a person") != NULL);
    CHECK(test, strstr(person_buf, "reason=sign-in needed") != NULL);
    CHECK(test, strstr(person_buf, "site=23") != NULL);
}

static void posting_person_check_list(ctest_t *test) {
    posting_person_call_tool(test, POSTING_TOOL_WAITING_ALL, 10u, "{}");
    CHECK(test, strstr(person_buf, "needs_person site=23 reason=sign-in needed") != NULL);
    CHECK(test, strstr(person_buf, "action=clear site_id=23 reason=4") != NULL);
    CHECK(test, strstr(person_buf, "do=Sign in at the console.") != NULL);
}

static void posting_person_clear(ctest_t *test) {
    posting_person_call_tool(test, POSTING_TOOL_CLEAR, 20u, "{\"site_id\":23,\"reason\":4}");
    CHECK(test, strstr(person_buf, "Cleared stop site_id=23 reason=4") != NULL);
}

static uint8_t posting_person_last_audit_action(void) {
    for (uint32_t index = person_bench.record_count; index > 0u; index--) {
        const posting_bench_record *record = &person_bench.records[index - 1u];
        editorial_posting_audited audited;
        if (record->head.kind != EDITORIAL_POSTING_AUDITED || record->head.len != sizeof audited) continue;
        memcpy(&audited, record->payload, sizeof audited);
        return audited.action;
    }
    return 0;
}

static void posting_person_unknown_tool(ctest_t *test) {
    posting_person_call_tool(test, 24u, 20u, "{\"site_id\":23,\"reason\":4}");
    CHECK(test, strstr(person_buf, "this tool is not in the version of the server") != NULL);
    CHECK_EQ_U64(test, posting_bench_count_kind(&person_bench, EDITORIAL_DESK_CLEARED), 0);
    CHECK_EQ_U64(test, posting_person_alert_count(), 1u);
    CHECK_EQ_U64(test, posting_person_last_audit_action(), 22u);
}

static void posting_person_first_stop(ctest_t *test, int64_t *first_us) {
    const posting_alert_record *record = posting_person_active_alert();
    CHECK(test, record != NULL);
    if (record == NULL) return;
    CHECK_EQ_U64(test, record->count, 1u);
    CHECK_EQ_U64(test, record->site_id, 23u);
    CHECK_EQ_U64(test, record->reason, 4u);
    *first_us = record->first_us;
}

static void posting_person_repeat_stop(ctest_t *test, int64_t first_us) {
    const posting_alert_record *record;
    posting_person_stop(test, 31u);
    CHECK_EQ_U64(test, posting_person_alert_count(), 1u);
    record = posting_person_active_alert();
    CHECK(test, record != NULL);
    if (record != NULL) {
        CHECK_EQ_U64(test, record->count, 2u);
        CHECK_EQ_I64(test, record->first_us, first_us);
    }
}

static void posting_person_check_replay(ctest_t *test, int64_t first_us) {
    const posting_alert_record *record;
    posting_person_stop(test, 32u);
    CHECK_EQ_U64(test, posting_person_alert_count(), 1u);
    record = posting_person_active_alert();
    CHECK(test, record != NULL);
    if (record == NULL) return;
    CHECK_EQ_U64(test, record->count, 1u);
    CHECK(test, record->first_us > first_us);
    CHECK(test, posting_bench_alerts(&person_bench) != NULL);
    memcpy(&person_before, posting_bench_alerts(&person_bench), sizeof person_before);
    CHECK(test, posting_bench_restart(&person_bench));
    CHECK(test, posting_bench_alerts(&person_bench)->has_started != 0);
    person_before.has_started = 1u;
    person_before.started_us = posting_bench_alerts(&person_bench)->started_us;
    CHECK_EQ_MEM(test, &person_before, sizeof person_before, posting_bench_alerts(&person_bench),
                 sizeof person_before);
}

static void t_person_stop_alert_where_clear_and_replay(ctest_t *test) {
    int64_t first_us = 0;
    posting_person_setup(test);
    posting_person_stop(test, 30u);
    CHECK_EQ_U64(test, posting_person_alert_count(), 1u);
    posting_person_check_where(test, 30u);
    posting_person_check_list(test);
    posting_person_first_stop(test, &first_us);
    posting_person_repeat_stop(test, first_us);
    posting_person_clear(test);
    CHECK_EQ_U64(test, posting_person_alert_count(), 0u);
    posting_person_check_replay(test, first_us);
}

static void posting_person_week_rule(ctest_t *test) {
    editorial_rule_zone_set zone = {.std_offset_s = 0, .dst_offset_s = 0};
    editorial_rule_week_batch rule = {.channel = 7u, .enabled = 1u};
    posting_person_send_event(test, EDITORIAL_RULE_ZONE_SET, &zone, sizeof zone);
    posting_person_send_event(test, EDITORIAL_RULE_WEEK_BATCH_SET, &rule, sizeof rule);
}

static evstep_rc posting_person_draft_chan7(posting_bench *bench, uint32_t num, const char *text) {
    editorial_draft_wanted req;
    size_t text_len = strlen(text);
    if (text_len > 32u) return EVSTEP_ARG;
    memset(&req, 0, sizeof req);
    posting_bench_id(req.post_id, 0x10u, num);
    posting_bench_id(req.event_id, 0x20u, num);
    req.event_start_utc = POSTING_BENCH_START_UTC + 691200;
    req.revision = 1u;
    req.text_bytes = (uint16_t)text_len;
    req.channel = 7u;
    req.brand = 1u;
    req.lang[0] = 'e';
    req.lang[1] = 'n';
    req.origin = EDITORIAL_ORIGIN_SYSTEM;
    req.actor = EDITORIAL_ORIGIN_SYSTEM;
    memcpy(posting_person_draft_payload, &req, sizeof req);
    memcpy(posting_person_draft_payload + sizeof req, text, text_len);
    return posting_bench_step(bench, EDITORIAL_DRAFT_WANTED, posting_person_draft_payload,
                              (uint32_t)(sizeof req + text_len));
}

static evstep_rc posting_person_approve_chan7(posting_bench *bench, uint32_t num) {
    editorial_approve_wanted req;
    memset(&req, 0, sizeof req);
    posting_bench_id(req.post_id, 0x10u, num);
    req.revision = 1u;
    req.person = 20u;
    req.actor = EDITORIAL_ORIGIN_PERSON;
    if (!posting_bench_approval_hash(bench, req.post_id, req.content_hash)) return EVSTEP_ARG;
    return posting_bench_step(bench, EDITORIAL_APPROVE_WANTED, &req, sizeof req);
}

static void t_held_week_batch_and_desk_alert_both_show(ctest_t *test) {
    posting_person_setup(test);
    posting_person_stop(test, 30u);
    CHECK_EQ_U64(test, posting_person_alert_count(), 1u);
    posting_person_week_rule(test);
    CHECK_EQ_I64(test, posting_person_draft_chan7(&person_bench, 31u, "Held weekly post"), EVSTEP_DONE);
    CHECK_EQ_I64(test, posting_person_draft_chan7(&person_bench, 32u, "Blocking weekly draft"), EVSTEP_DONE);
    CHECK_EQ_I64(test, posting_person_approve_chan7(&person_bench, 31u), EVSTEP_DONE);
    posting_person_call_tool(test, POSTING_TOOL_WAITING_ALL, 10u, "{}");
    CHECK(test, strstr(person_buf, "held_batches count=1") != NULL);
    CHECK(test, strstr(strstr(person_buf, "held_batches"), "action=approve post_id=10000000000000000000000000000020") != NULL);
    CHECK(test, strstr(person_buf, "needs_person site=23 reason=sign-in needed") != NULL);
    CHECK(test, strstr(person_buf, "desk_runs count=1") != NULL);
    CHECK(test, strstr(person_buf, "action=clear site_id=23 reason=4") != NULL);
}

static void t_unknown_tool_refused_and_keeps_alert_open(ctest_t *test) {
    posting_person_setup(test);
    posting_person_stop(test, 33u);
    CHECK_EQ_U64(test, posting_person_alert_count(), 1u);
    posting_person_unknown_tool(test);
    CHECK_EQ_U64(test, posting_person_alert_count(), 1u);
}

CTEST_SUITE("posting_person_system",
            {"stop_alert_where_clear_and_replay", t_person_stop_alert_where_clear_and_replay},
            {"held_week_batch_and_desk_alert_both_show", t_held_week_batch_and_desk_alert_both_show},
            {"unknown_tool_refused_and_keeps_alert_open", t_unknown_tool_refused_and_keeps_alert_open})
