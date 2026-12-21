#include <stdint.h>
#include <stdio.h>
#include <string.h>

#include "ctest/ctest.h"
#include "lib/mod/call/catalog/call_catalog.h"
#include "lib/mod/clock/catalog/clock_catalog.h"
#include "systems/posting/editorial/catalog/editorial_catalog.h"
#include "systems/posting/foreign/posting_foreign.h"
#include "systems/posting/system/tests/posting_e2e_helpers.h"

static posting_bench posting_gone_bench;
static unsigned char posting_gone_buf[2048];

static void posting_gone_hex(const uint8_t bytes[16], char out[33]) {
    static const char digits[] = "0123456789abcdef";
    for (uint32_t idx = 0; idx < 16u; idx++) {
        out[idx * 2u] = digits[(bytes[idx] >> 4) & 0x0Fu];
        out[idx * 2u + 1u] = digits[bytes[idx] & 0x0Fu];
    }
    out[32] = '\0';
}

static bool posting_gone_reply_contains(const char *needle) {
    size_t len = strlen(needle);
    for (uint32_t idx = 0; idx < posting_gone_bench.record_count; idx++) {
        const posting_bench_record *record = &posting_gone_bench.records[idx];
        const unsigned char *bytes;
        uint32_t count;
        if (record->head.kind != EDITORIAL_CALL_REPLY || record->head.len < CALL_REPLY_BYTES) continue;
        bytes = record->payload + CALL_REPLY_BYTES;
        count = record->head.len - CALL_REPLY_BYTES;
        for (uint32_t pos = 0; pos + len <= count; pos++) {
            if (memcmp(bytes + pos, needle, len) == 0) return true;
        }
    }
    return false;
}

static void posting_gone_call_tool(ctest_t *test, uint16_t tool, uint32_t person, const char *args) {
    call_request request;
    size_t args_len = strlen(args);
    uint32_t total = 0;
    memset(&request, 0, sizeof request);
    request.ticket = (call_ticket){.conn = 9000u, .person = person, .tool = tool, .caller = 1u};
    request.starts = 1u;
    request.address = (call_address){.system = 1u, .slot = EDITORIAL_SCOPE};
    request.args_bytes = (uint32_t)args_len;
    memcpy(posting_gone_buf, &request, sizeof request);
    memcpy(posting_gone_buf + sizeof request, args, args_len);
    total = (uint32_t)(sizeof request + args_len);
    CHECK_EQ_I64(test, posting_bench_routed(&posting_gone_bench, POSTING_FOREIGN_CALL_REQUEST_7,
                                            posting_gone_buf, total), EVSTEP_DONE);
}

static void posting_gone_seed_roles(ctest_t *test) {
    editorial_posting_editor_set reader = {.person = 10u, .role = 1u};
    editorial_posting_editor_set editor = {.person = 20u, .role = 2u};
    CHECK_EQ_I64(test, posting_bench_step(&posting_gone_bench, EDITORIAL_POSTING_EDITOR_SET, &reader, sizeof reader),
                 EVSTEP_DONE);
    CHECK_EQ_I64(test, posting_bench_step(&posting_gone_bench, EDITORIAL_POSTING_EDITOR_SET, &editor, sizeof editor),
                 EVSTEP_DONE);
}

static void posting_gone_setup_live(ctest_t *test) {
    e2e_chan_spec channel = {.channel = 4u, .mode = 1u, .outcome_class = 1u, .service = 4u, .flags = 0u};
    e2e_post_spec spec = {.num = 12u, .channel = 4u, .mode = 1u, .text = "Watched social post",
                          .due_utc = POSTING_BENCH_START_UTC + 50};
    e2e_answer_spec answer = {.status = 200u, .outcome = 0u, .exchanged = 1u,
                              .body = "{\"id\":\"100000000001_555\"}"};
    ev_started started = {.starts = 1u};
    CHECK(test, e2e_open(&posting_gone_bench));
    CHECK_EQ_I64(test, posting_bench_step(&posting_gone_bench, EV_KIND_STARTED, &started, sizeof started), EVSTEP_DONE);
    posting_gone_seed_roles(test);
    CHECK_EQ_I64(test, e2e_set_channel(&posting_gone_bench, &channel), EVSTEP_DONE);
    CHECK_EQ_I64(test, e2e_set_route_id(&posting_gone_bench, 4u, 2u, "100000000001"), EVSTEP_DONE);
    CHECK_EQ_I64(test, e2e_set_switch(&posting_gone_bench, 4u, 1u), EVSTEP_DONE);
    CHECK_EQ_I64(test, e2e_schedule_to_due(&posting_gone_bench, &spec), EVSTEP_DONE);
    CHECK_EQ_I64(test, e2e_tick_channels(&posting_gone_bench, 1u), EVSTEP_DONE);
    CHECK_EQ_I64(test, e2e_answer_latest_go(&posting_gone_bench, &answer), EVSTEP_DONE);
    e2e_drain_editorial(&posting_gone_bench, 3u);
}

static void posting_gone_absent_check(ctest_t *test, const e2e_answer_spec *empty) {
    CHECK_EQ_I64(test, e2e_tick_kind(&posting_gone_bench, CHANNELS_CLOCK_TICK, 1u), EVSTEP_DONE);
    CHECK_EQ_I64(test, e2e_tick_channels(&posting_gone_bench, 601u), EVSTEP_DONE);
    CHECK_EQ_I64(test, e2e_answer_latest_go(&posting_gone_bench, empty), EVSTEP_DONE);
}

static void posting_gone_watch_twice(ctest_t *test) {
    e2e_answer_spec empty = {.status = 200u, .outcome = 0u, .exchanged = 1u, .body = "{\"data\":[]}"};
    posting_gone_absent_check(test, &empty);
    posting_gone_absent_check(test, &empty);
}

static uint32_t posting_gone_alert_count(uint8_t kind) {
    const posting_alerts_state *alerts = posting_bench_alerts(&posting_gone_bench);
    uint32_t total = 0;
    if (alerts == NULL) return 0;
    for (uint32_t slot = 0; slot < POSTING_ALERTS_CAP; slot++) {
        if (alerts->records[slot].active != 0 && alerts->records[slot].kind == kind) total += 1u;
    }
    return total;
}

static const pub_marks_record *posting_gone_mark(ctest_t *test, const uint8_t pub_id[16]) {
    const pub_marks_state *marks = posting_bench_marks(&posting_gone_bench);
    const pub_marks_record *record;
    CHECK(test, marks != NULL);
    if (marks == NULL) return NULL;
    record = pub_marks_find(marks, pub_id, 4u);
    CHECK(test, record != NULL);
    return record;
}

static const publications_record *posting_gone_publication(ctest_t *test, const uint8_t pub_id[16]) {
    const publications_book *pubs = posting_bench_pubs(&posting_gone_bench);
    const publications_record *record;
    CHECK(test, pubs != NULL);
    if (pubs == NULL) return NULL;
    record = publications_by_id(pubs, pub_id);
    CHECK(test, record != NULL && record->state == EDITORIAL_PUB_LIVE_STATE);
    CHECK(test, core_str_eq(publications_remote_id(pubs, record),
                            core_str_from_cstr("100000000001_555")));
    return record;
}

static void posting_gone_call_where(ctest_t *test) {
    char args[80];
    char hex_event[33];
    memset(hex_event, 0, sizeof hex_event);
    posting_bench_id(posting_gone_buf, 0x20u, 12u);
    posting_gone_hex(posting_gone_buf, hex_event);
    (void)snprintf(args, sizeof args, "{\"event_id\":\"%s\"}", hex_event);
    posting_gone_call_tool(test, POSTING_TOOL_WHERE, 10u, args);
}

static void posting_gone_due_attempts(ctest_t *test) {
    posting_bench_call due = {.num = 12u, .rev = 1u, .mode = 1u, .actor = 1u};
    posting_bench_call reschedule = {.num = 12u, .rev = 1u, .actor = 2u, .due_utc = POSTING_BENCH_START_UTC + 5000};
    CHECK_EQ_I64(test, posting_bench_pub_due(&posting_gone_bench, &due), EVSTEP_DONE);
    CHECK_EQ_I64(test, posting_bench_schedule_post(&posting_gone_bench, &reschedule), EVSTEP_DONE);
    e2e_drain_editorial(&posting_gone_bench, 3u);
    CHECK_EQ_I64(test, e2e_tick_kind(&posting_gone_bench, EDITORIAL_CLOCK_TICK, 6000u), EVSTEP_DONE);
    e2e_drain_editorial(&posting_gone_bench, 2u);
}

static void posting_gone_number(uint64_t value, char *out, size_t capacity) {
    static const char digits[] = "0123456789";
    char reverse[24];
    size_t count = 0;
    size_t written = 0;
    if (capacity == 0) return;
    if (value == 0 && written + 1u < capacity) out[written++] = digits[0];
    while (value > 0 && count < sizeof reverse) {
        reverse[count++] = digits[value % 10u];
        value /= 10u;
    }
    while (count > 0 && written + 1u < capacity) {
        count--;
        out[written++] = reverse[count];
    }
    out[written] = '\0';
}

static void posting_gone_check_no_resend(ctest_t *test, uint32_t wants, uint32_t requests, uint32_t started) {
    CHECK_EQ_U64(test, e2e_area_count_kind(&posting_gone_bench, CHANNELS_OUTCALL_WANT), wants);
    CHECK_EQ_U64(test, e2e_area_count_kind(&posting_gone_bench, CHANNELS_OUTCALL_REQUEST), requests);
    CHECK_EQ_U64(test, e2e_area_count_kind(&posting_gone_bench, CHANNELS_STARTED), started);
}

static void posting_gone_check_restart(ctest_t *test, uint32_t wants, uint32_t requests, uint32_t started) {
    CHECK(test, posting_bench_restart(&posting_gone_bench));
    CHECK_EQ_I64(test, e2e_tick_channels(&posting_gone_bench, 601u), EVSTEP_DONE);
    e2e_drain_editorial(&posting_gone_bench, 2u);
    posting_gone_check_no_resend(test, wants, requests, started);
}

static void posting_gone_check_where_and_restart(ctest_t *test, const uint8_t pub_id[16]) {
    char needle[64];
    char utc_text[24];
    const pub_marks_record *mark = posting_gone_mark(test, pub_id);
    uint32_t wants_before;
    uint32_t requests_before;
    uint32_t started_before;
    int64_t gone_utc;
    if (mark == NULL) return;
    gone_utc = mark->gone_utc;
    CHECK(test, gone_utc > 0);
    (void)posting_gone_publication(test, pub_id);
    posting_gone_number((uint64_t)gone_utc, utc_text, sizeof utc_text);
    (void)snprintf(needle, sizeof needle, "gone=1 gone_utc=%s", utc_text);
    posting_gone_call_where(test);
    CHECK(test, posting_gone_reply_contains(needle));
    CHECK(test, posting_gone_reply_contains("state=live"));
    wants_before = e2e_area_count_kind(&posting_gone_bench, CHANNELS_OUTCALL_WANT);
    requests_before = e2e_area_count_kind(&posting_gone_bench, CHANNELS_OUTCALL_REQUEST);
    started_before = e2e_area_count_kind(&posting_gone_bench, CHANNELS_STARTED);
    posting_gone_due_attempts(test);
    posting_gone_check_no_resend(test, wants_before, requests_before, started_before);
    posting_gone_check_restart(test, wants_before, requests_before, started_before);
}

static void t_live_post_gone_shows_in_where_and_is_not_resent_across_restart(ctest_t *test) {
    uint8_t pub_id[16];
    const pub_marks_record *mark;
    const publications_record *record;
    posting_gone_setup_live(test);
    e2e_pub_id_of(12u, 1u, 4u, pub_id);
    record = posting_gone_publication(test, pub_id);
    if (record == NULL) return;
    CHECK_EQ_U64(test, pub_marks_count(posting_bench_marks(&posting_gone_bench)), 0u);
    posting_gone_watch_twice(test);
    mark = posting_gone_mark(test, pub_id);
    if (mark == NULL) return;
    CHECK_EQ_U64(test, mark->channel, 4u);
    posting_gone_check_where_and_restart(test, pub_id);
    CHECK(test, posting_bench_restart(&posting_gone_bench));
    CHECK_EQ_I64(test, e2e_tick_channels(&posting_gone_bench, 601u), EVSTEP_DONE);
    (void)posting_gone_publication(test, pub_id);
    (void)posting_gone_mark(test, pub_id);
}

static void posting_gone_withdraw(ctest_t *test) {
    char args[160];
    char hex_post[33];
    uint8_t post_id[16];
    posting_bench_id(post_id, 0x10u, 12u);
    posting_gone_hex(post_id, hex_post);
    (void)snprintf(args, sizeof args, "{\"post_id\":\"%s\",\"note\":\"gone\"}", hex_post);
    posting_gone_call_tool(test, POSTING_TOOL_WITHDRAW, 20u, args);
    CHECK(test, posting_gone_reply_contains("Withdrawn post "));
}

static void t_gone_alert_raised_once_and_closed_by_person_withdraw(ctest_t *test) {
    uint8_t pub_id[16];
    posting_gone_setup_live(test);
    e2e_pub_id_of(12u, 1u, 4u, pub_id);
    posting_gone_watch_twice(test);
    CHECK_EQ_U64(test, posting_gone_alert_count(POSTING_ALERT_POST_GONE), 1u);
    posting_gone_withdraw(test);
    CHECK_EQ_U64(test, posting_gone_alert_count(POSTING_ALERT_POST_GONE), 0u);
}

CTEST_SUITE("posting_gone_system",
            {"live_post_gone_shows_in_where_and_is_not_resent_across_restart",
             t_live_post_gone_shows_in_where_and_is_not_resent_across_restart},
            {"gone_alert_raised_once_and_closed_by_person_withdraw",
             t_gone_alert_raised_once_and_closed_by_person_withdraw})
