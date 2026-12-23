#include <stdio.h>
#include <string.h>

#include "ctest/ctest.h"
#include "lib/mod/call/catalog/call_catalog.h"
#include "lib/view/rows/rows.h"
#include "systems/posting/system/tests/posting_e2e_helpers.h"
#include "systems/venue/calendar/catalog/calendar_catalog.h"

enum { DESK_CHECK_POST = 31, DESK_CHECK_WORKER = 77, DESK_CHECK_EDITOR = 20, DESK_CHECK_ROOM = 2048, DESK_CHECK_REPLY = 8192 };

typedef enum desk_check_step {
    DESK_CHECK_BEFORE_RENEW = 1,
    DESK_CHECK_BEFORE_BLOB = 2,
    DESK_CHECK_BEFORE_REPORT = 3
} desk_check_step;

typedef struct desk_check_row {
    void (*change)(ctest_t *test);
    const char *renew_text;
    const char *alert_text;
} desk_check_row;

static const char DESK_CHECK_ONLINE[] = "https://desk.example.test/p/31";
static posting_bench desk_check_bench;
static _Alignas(8) unsigned char desk_check_room[DESK_CHECK_ROOM];
static char desk_check_args[1024];
static char desk_check_reply[DESK_CHECK_REPLY];
static char desk_check_job[33];
static char desk_check_pub[33];
static char desk_check_blob_hash[65];
static uint8_t desk_check_pub_id[EDITORIAL_ID_BYTES];
static uint64_t desk_check_starts;

static void desk_check_take(ctest_t *test, uint16_t kind, const void *payload, uint32_t len) {
    CHECK_EQ_I64(test, posting_bench_step(&desk_check_bench, kind, payload, len), EVSTEP_DONE);
}

static void desk_check_event(ctest_t *test, int64_t start_utc, uint8_t status) {
    calendar_event_set event = {.start_utc = start_utc, .end_utc = start_utc + 7200, .brand = 1u, .status = status};
    posting_bench_id(event.event_id, 0x20u, DESK_CHECK_POST);
    CHECK_EQ_I64(test, posting_bench_routed(&desk_check_bench, POSTING_FOREIGN_CALENDAR_EVENT_SET, &event, sizeof event),
                 EVSTEP_DONE);
}

static void desk_check_change_withdrawn(ctest_t *test) {
    posting_bench_call call = {.num = DESK_CHECK_POST, .rev = 1u, .person = DESK_CHECK_EDITOR, .actor = 2u, .text = "not now"};
    CHECK_EQ_I64(test, posting_bench_withdraw(&desk_check_bench, &call), EVSTEP_DONE);
}

static void desk_check_change_cancelled(ctest_t *test) {
    desk_check_event(test, POSTING_BENCH_START_UTC + 7200, POSTING_CONTENT_STATUS_CANCELLED);
}

static void desk_check_change_moved(ctest_t *test) {
    desk_check_event(test, POSTING_BENCH_START_UTC + 10800, POSTING_CONTENT_STATUS_PUBLISHED);
}

static void desk_check_change_removed(ctest_t *test) {
    calendar_drop_event event = {0};
    posting_bench_id(event.event_id, 0x20u, DESK_CHECK_POST);
    CHECK_EQ_I64(test, posting_bench_routed(&desk_check_bench, POSTING_FOREIGN_CALENDAR_EVENT_REMOVED, &event, sizeof event),
                 EVSTEP_DONE);
}

static void desk_check_change_halted(ctest_t *test) {
    editorial_channel_set fact = {.channel = 7u, .mode = EDITORIAL_MODE_DESK, .enabled = 0u, .lang_count = 1u, .name_bytes = 4u};
    memcpy(desk_check_room, &fact, sizeof fact);
    memcpy(desk_check_room + sizeof fact, "chan", 4u);
    desk_check_take(test, EDITORIAL_CHANNEL_SET, desk_check_room, (uint32_t)sizeof fact + 4u);
}

static void desk_check_change_nothing(ctest_t *test) {
    CHECK(test, desk_check_bench.next_seq > 0u);
}

static const desk_check_row desk_check_rows[] = {
    {desk_check_change_withdrawn, "bad_content: the post was withdrawn", "alert kind=pub_attention "},
    {desk_check_change_cancelled, "bad_content: the event was cancelled", "alert kind=pub_attention "},
    {desk_check_change_moved, "bad_content: the event moved", "alert kind=pub_attention "},
    {desk_check_change_removed, "bad_content: the event is gone", "alert kind=pub_attention "},
    {desk_check_change_halted, "bad_content: the channel is switched off", NULL},
    {desk_check_change_nothing, NULL, NULL},
};
enum { DESK_CHECK_ROWS = sizeof desk_check_rows / sizeof desk_check_rows[0] };

static bool desk_check_read_reply(uint16_t kind) {
    const posting_bench_record *record = posting_bench_first_kind(&desk_check_bench, kind);
    call_reply reply;
    core_buf_t text;
    desk_check_reply[0] = '\0';
    if (record == NULL || record->head.len < sizeof reply) return false;
    memcpy(&reply, record->payload, sizeof reply);
    if (!core_buf_init(&text, desk_check_reply, sizeof desk_check_reply - 1u)) return false;
    if (rows_render(record->payload + sizeof reply, record->head.len - CALL_REPLY_BYTES, &text) != ROWS_RENDERED) return false;
    desk_check_reply[text.len] = '\0';
    return reply.is_error == 0;
}

static bool desk_check_call(ctest_t *test, const call_ticket *ticket, uint16_t slot, const char *args) {
    size_t args_len = strlen(args);
    call_request request = {.ticket = *ticket, .starts = desk_check_starts, .address = {.system = 1u, .slot = slot}};
    request.args_bytes = (uint32_t)args_len;
    memcpy(desk_check_room, &request, sizeof request);
    memcpy(desk_check_room + sizeof request, args, args_len);
    CHECK_EQ_I64(test, posting_bench_routed(&desk_check_bench, POSTING_FOREIGN_CALL_REQUEST_7, desk_check_room,
                                            (uint32_t)(sizeof request + args_len)), EVSTEP_DONE);
    return desk_check_read_reply(slot == ASSIST_SCOPE ? ASSIST_CALL_REPLY : EDITORIAL_CALL_REPLY);
}

static bool desk_check_ask(ctest_t *test, uint16_t tool) {
    call_ticket ticket = {.conn = 500u, .person = DESK_CHECK_WORKER, .tool = tool, .caller = CALL_CALLER_READER};
    return desk_check_call(test, &ticket, ASSIST_SCOPE, desk_check_args);
}

static void desk_check_setup(ctest_t *test) {
    ev_started started = {.starts = 1u};
    editorial_posting_editor_set editor = {.person = DESK_CHECK_EDITOR, .role = 2u};
    e2e_chan_spec chan = {.channel = 7u, .mode = EDITORIAL_MODE_DESK, .outcome_class = 4u};
    assist_playbook_set playbook = {.playbook_hash = {0x5Au}, .channel = 7u, .name_bytes = 8u};
    assist_desk_caller_set caller = {.person = DESK_CHECK_WORKER, .enabled = 1u};
    assist_desk_site_set site = {.site_id = 3u, .channel = 7u, .flags = 1u};
    CHECK(test, e2e_open(&desk_check_bench));
    desk_check_starts = 1u;
    desk_check_take(test, EV_KIND_STARTED, &started, sizeof started);
    desk_check_take(test, EDITORIAL_POSTING_EDITOR_SET, &editor, sizeof editor);
    CHECK_EQ_I64(test, e2e_set_channel(&desk_check_bench, &chan), EVSTEP_DONE);
    memcpy(desk_check_room, &playbook, sizeof playbook);
    memcpy(desk_check_room + sizeof playbook, "desk_pub", 8u);
    desk_check_take(test, ASSIST_PLAYBOOK_SET, desk_check_room, (uint32_t)sizeof playbook + 8u);
    desk_check_take(test, ASSIST_DESK_CALLER_SET, &caller, sizeof caller);
    desk_check_take(test, ASSIST_DESK_SITE_SET, &site, sizeof site);
}

static void desk_check_hex(const uint8_t *bytes, size_t len, char *out) {
    for (size_t index = 0; index < len; index++) (void)snprintf(out + index * 2u, 3u, "%02x", bytes[index]);
}

static void desk_check_claim_later(ctest_t *test, uint32_t later_s) {
    static const char label[] = "\"text_hash\":\"";
    e2e_post_spec spec = {.num = DESK_CHECK_POST, .channel = 7u, .mode = EDITORIAL_MODE_DESK, .text = "Desk copy",
                          .due_utc = POSTING_BENCH_START_UTC + 50 + (int64_t)later_s};
    uint8_t job_id[ASSIST_ID_BYTES];
    const char *found;
    desk_check_setup(test);
    CHECK_EQ_I64(test, e2e_schedule_to_due(&desk_check_bench, &spec), EVSTEP_DONE);
    CHECK_EQ_I64(test, e2e_tick_kind(&desk_check_bench, EDITORIAL_CLOCK_TICK, later_s), EVSTEP_DONE);
    CHECK_EQ_I64(test, e2e_tick_kind(&desk_check_bench, ASSIST_CLOCK_TICK, 1u), EVSTEP_DONE);
    e2e_pub_id_of(DESK_CHECK_POST, 1u, 7u, desk_check_pub_id);
    CHECK(test, desk_jobs_job_key(desk_check_pub_id, job_id));
    desk_check_hex(desk_check_pub_id, sizeof desk_check_pub_id, desk_check_pub);
    desk_check_hex(job_id, sizeof job_id, desk_check_job);
    (void)snprintf(desk_check_args, sizeof desk_check_args, "{}");
    CHECK(test, desk_check_ask(test, 0u));
    found = strstr(desk_check_reply, label);
    CHECK(test, found != NULL);
    if (found != NULL) (void)snprintf(desk_check_blob_hash, sizeof desk_check_blob_hash, "%.64s", found + strlen(label));
    e2e_drain_editorial(&desk_check_bench, 2u);
}

static void desk_check_claim(ctest_t *test) {
    desk_check_claim_later(test, 0u);
}

static bool desk_check_renew(ctest_t *test) {
    (void)snprintf(desk_check_args, sizeof desk_check_args, "{\"job_id\":\"%s\",\"lease_seq\":1}", desk_check_job);
    return desk_check_ask(test, 2u);
}

static bool desk_check_blob(ctest_t *test) {
    (void)snprintf(desk_check_args, sizeof desk_check_args, "{\"job_id\":\"%s\",\"lease_seq\":1,\"hash\":\"%s\"}",
                   desk_check_job, desk_check_blob_hash);
    return desk_check_ask(test, 12u);
}

static bool desk_check_report(ctest_t *test, const char *result) {
    (void)snprintf(desk_check_args, sizeof desk_check_args,
                   "{\"job_id\":\"%s\",\"pub_id\":\"%s\",\"lease_seq\":1,%s,\"evidence_hashes\":[]}",
                   desk_check_job, desk_check_pub, result);
    return desk_check_ask(test, 1u);
}

static bool desk_check_report_live(ctest_t *test) {
    char result[160];
    (void)snprintf(result, sizeof result, "\"result\":\"live\",\"stop_reason\":0,\"submitted\":true,\"url\":\"%s\"",
                   DESK_CHECK_ONLINE);
    return desk_check_report(test, result);
}

static const publications_record *desk_check_record(void) {
    return publications_by_id(posting_bench_pubs(&desk_check_bench), desk_check_pub_id);
}

static void desk_check_alerts(ctest_t *test) {
    call_ticket ticket = {.conn = 501u, .person = DESK_CHECK_EDITOR, .tool = POSTING_TOOL_ALERTS,
                          .caller = CALL_CALLER_PERSON};
    CHECK(test, desk_check_call(test, &ticket, EDITORIAL_SCOPE, "{}"));
}

static void desk_check_restart(ctest_t *test) {
    CHECK(test, posting_bench_restart(&desk_check_bench));
    desk_check_starts = e2e_area_count_kind(&desk_check_bench, EV_KIND_STARTED) + 1u;
}

static void desk_check_run_to(ctest_t *test, const desk_check_row *row, desk_check_step step, bool restart) {
    desk_check_claim(test);
    if (step >= DESK_CHECK_BEFORE_BLOB) CHECK(test, desk_check_renew(test));
    if (step >= DESK_CHECK_BEFORE_REPORT) CHECK(test, desk_check_blob(test));
    row->change(test);
    if (restart) desk_check_restart(test);
}

static void desk_check_stopped_for_good(ctest_t *test) {
    CHECK(test, desk_check_report(test, "\"result\":\"stopped\",\"stop_reason\":3,\"submitted\":false"));
    CHECK_EQ_STR(test, desk_check_reply, "{\"status\":\"ok\"}");
    for (uint32_t round = 0; round < 3u; round++) {
        e2e_drain_editorial(&desk_check_bench, 3u);
        CHECK_EQ_I64(test, e2e_tick_kind(&desk_check_bench, ASSIST_CLOCK_TICK, 900u), EVSTEP_DONE);
    }
    CHECK_EQ_U64(test, e2e_area_count_kind(&desk_check_bench, ASSIST_JOB_OPENED), 1u);
    CHECK_EQ_U64(test, e2e_area_count_kind(&desk_check_bench, EDITORIAL_PUB_LIVE), 0u);
    (void)snprintf(desk_check_args, sizeof desk_check_args, "{}");
    CHECK(test, desk_check_ask(test, 0u));
    CHECK_EQ_STR(test, desk_check_reply, "{\"status\":\"none\"}");
}

static void desk_check_renew_row(ctest_t *test, const desk_check_row *row, bool restart) {
    desk_check_run_to(test, row, DESK_CHECK_BEFORE_RENEW, restart);
    CHECK_EQ_U64(test, desk_check_renew(test) ? 1u : 0u, row->renew_text == NULL ? 1u : 0u);
    CHECK_EQ_U64(test, e2e_area_count_kind(&desk_check_bench, ASSIST_LEASE_RENEWED), row->renew_text == NULL ? 1u : 0u);
    if (row->renew_text == NULL) return;
    CHECK_EQ_STR(test, desk_check_reply, row->renew_text);
    desk_check_stopped_for_good(test);
}

static void t_desk_check_between_claim_and_renew(ctest_t *test) {
    for (size_t index = 0; index < DESK_CHECK_ROWS; index++) {
        desk_check_renew_row(test, &desk_check_rows[index], false);
        desk_check_renew_row(test, &desk_check_rows[index], true);
    }
}

static void desk_check_blob_row(ctest_t *test, const desk_check_row *row, bool restart) {
    desk_check_run_to(test, row, DESK_CHECK_BEFORE_BLOB, restart);
    CHECK_EQ_U64(test, desk_check_blob(test) ? 1u : 0u, row->renew_text == NULL ? 1u : 0u);
    if (row->renew_text == NULL) return;
    CHECK_EQ_STR(test, desk_check_reply, "not_found");
    CHECK(test, !desk_check_renew(test));
    CHECK_EQ_STR(test, desk_check_reply, row->renew_text);
    desk_check_stopped_for_good(test);
}

static void t_desk_check_between_renew_and_blob(ctest_t *test) {
    for (size_t index = 0; index < DESK_CHECK_ROWS; index++) {
        desk_check_blob_row(test, &desk_check_rows[index], false);
        desk_check_blob_row(test, &desk_check_rows[index], true);
    }
}

static void desk_check_alert_row(ctest_t *test, const desk_check_row *row) {
    CHECK(test, strstr(desk_check_reply, "alerts: 1 dropped=0\n") != NULL);
    CHECK(test, strstr(desk_check_reply, row->alert_text) != NULL);
    CHECK(test, strstr(desk_check_reply, desk_check_pub) != NULL);
    CHECK(test, strstr(desk_check_reply, " severity=person ") != NULL);
    CHECK(test, strstr(desk_check_reply, " reason=old post remains live; remove it by hand ") != NULL);
    CHECK(test, strstr(desk_check_reply, " address=https://desk.example.test/p/31 ") != NULL);
}

static void desk_check_live_row(ctest_t *test, const desk_check_row *row) {
    const publications_record *record = desk_check_record();
    CHECK(test, record != NULL);
    if (record == NULL) return;
    CHECK_EQ_U64(test, record->state, EDITORIAL_PUB_LIVE_STATE);
    CHECK(test, core_str_eq(publications_url(posting_bench_pubs(&desk_check_bench), record),
                            core_str_from_cstr(DESK_CHECK_ONLINE)));
    desk_check_alerts(test);
    if (row->alert_text == NULL) CHECK_EQ_STR(test, desk_check_reply, "alerts: 0 dropped=0\n");
    else desk_check_alert_row(test, row);
}

static void desk_check_report_row(ctest_t *test, const desk_check_row *row, bool restart) {
    desk_check_run_to(test, row, DESK_CHECK_BEFORE_REPORT, restart);
    CHECK(test, desk_check_report_live(test));
    CHECK_EQ_STR(test, desk_check_reply, "{\"status\":\"ok\"}");
    CHECK_EQ_U64(test, e2e_area_count_kind(&desk_check_bench, ASSIST_JOB_REPORTED), 1u);
    if (restart) desk_check_restart(test);
    e2e_drain_editorial(&desk_check_bench, 3u);
    desk_check_live_row(test, row);
    if (restart) desk_check_restart(test);
    desk_check_live_row(test, row);
}

static void t_desk_check_between_blob_and_report(ctest_t *test) {
    for (size_t index = 0; index < DESK_CHECK_ROWS; index++) {
        desk_check_report_row(test, &desk_check_rows[index], false);
        desk_check_report_row(test, &desk_check_rows[index], true);
    }
}

static void t_desk_check_change_after_the_report_still_tells(ctest_t *test) {
    for (size_t index = 0; index < 4u; index++) {
        desk_check_run_to(test, &desk_check_rows[DESK_CHECK_ROWS - 1u], DESK_CHECK_BEFORE_REPORT, false);
        CHECK(test, desk_check_report_live(test));
        desk_check_rows[index].change(test);
        e2e_drain_editorial(&desk_check_bench, 3u);
        desk_check_live_row(test, &desk_check_rows[index]);
    }
}

static void desk_check_plan_again(ctest_t *test) {
    editorial_schedule_wanted again = {.revision = 1u, .channel = 7u, .actor = 2u};
    posting_bench_id(again.post_id, 0x10u, DESK_CHECK_POST);
    again.due_utc = POSTING_BENCH_START_UTC + (int64_t)desk_check_bench.tick_at_s + 5;
    desk_check_take(test, EDITORIAL_SCHEDULE_WANTED, &again, sizeof again);
    CHECK_EQ_I64(test, e2e_tick_kind(&desk_check_bench, EDITORIAL_CLOCK_TICK, 10u), EVSTEP_DONE);
    e2e_drain_editorial(&desk_check_bench, 3u);
    CHECK_EQ_I64(test, e2e_tick_kind(&desk_check_bench, ASSIST_CLOCK_TICK, 1u), EVSTEP_DONE);
    (void)snprintf(desk_check_args, sizeof desk_check_args, "{}");
    CHECK(test, desk_check_ask(test, 0u));
    CHECK(test, strstr(desk_check_reply, "\"text_hash\":\"") != NULL);
}

static void t_desk_check_no_claim_after_the_event_began(ctest_t *test) {
    e2e_post_spec spec = {.num = DESK_CHECK_POST, .channel = 7u, .mode = EDITORIAL_MODE_DESK, .text = "Desk copy",
                          .due_utc = POSTING_BENCH_START_UTC + 50};
    desk_check_setup(test);
    CHECK_EQ_I64(test, e2e_schedule_to_due(&desk_check_bench, &spec), EVSTEP_DONE);
    CHECK_EQ_I64(test, e2e_tick_kind(&desk_check_bench, EDITORIAL_CLOCK_TICK, 7300u), EVSTEP_DONE);
    e2e_drain_editorial(&desk_check_bench, 3u);
    CHECK_EQ_I64(test, e2e_tick_kind(&desk_check_bench, ASSIST_CLOCK_TICK, 1u), EVSTEP_DONE);
    (void)snprintf(desk_check_args, sizeof desk_check_args, "{}");
    (void)desk_check_ask(test, 0u);
    CHECK(test, strstr(desk_check_reply, "\"text_hash\":\"") == NULL);
    CHECK_EQ_U64(test, e2e_area_count_kind(&desk_check_bench, EDITORIAL_POST_MISSED), 1u);
    desk_check_alerts(test);
    CHECK(test, strstr(desk_check_reply, "alert kind=post_missed") != NULL);
    CHECK(test, strstr(desk_check_reply, "the event has already begun") != NULL);
    desk_check_plan_again(test);
}

static void t_desk_check_no_renew_after_the_event_began(ctest_t *test) {
    desk_check_claim_later(test, 7080u);
    CHECK_EQ_I64(test, e2e_tick_kind(&desk_check_bench, EDITORIAL_CLOCK_TICK, 40u), EVSTEP_DONE);
    CHECK(test, !desk_check_renew(test));
    CHECK_EQ_STR(test, desk_check_reply, "bad_content: the event has already begun");
}

CTEST_SUITE("posting_desk_check_system",
            {"between_claim_and_renew", t_desk_check_between_claim_and_renew},
            {"between_renew_and_blob", t_desk_check_between_renew_and_blob},
            {"between_blob_and_report", t_desk_check_between_blob_and_report},
            {"change_after_the_report_still_tells", t_desk_check_change_after_the_report_still_tells},
            {"no_claim_after_the_event_began", t_desk_check_no_claim_after_the_event_began},
            {"no_renew_after_the_event_began", t_desk_check_no_renew_after_the_event_began})
