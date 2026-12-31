#include <string.h>

#include "ctest/ctest.h"
#include "lib/base/core/buf.h"
#include "lib/mod/call/catalog/call_catalog.h"
#include "lib/rt/evcontract/evcontract.h"
#include "lib/view/rows/rows.h"
#include "systems/posting/editorial/posting_watch/posting_watch.h"

enum {
    POSTING_WATCH_EDGE_BUF = 131072,
    POSTING_WATCH_EDGE_READS = 13,
    POSTING_WATCH_EDGE_TEXT = 16384
};

typedef struct posting_watch_edge_sink {
    unsigned char reply_bytes[POSTING_WATCH_EDGE_BUF];
    unsigned char blob_bytes[POSTING_WATCH_EDGE_BUF];
    uint32_t reply_len;
    uint32_t reply_count;
    uint32_t blob_count;
    uint8_t is_error;
    uint8_t reserved[3];
    void *scratch;
    uint32_t scratch_bytes;
    uint16_t active_kind;
    uint16_t reserved_kind;
} posting_watch_edge_sink;

static posting_watch_edge_sink edge_sink;
static ev_view_read edge_reads[POSTING_WATCH_EDGE_READS];
static posts_state edge_posts;
static publications_book edge_pubs;
static drafting_state edge_drafting;
static posting_alerts_state edge_alerts;
static pub_marks_state edge_marks;
static posting_content_state edge_content;
static rules_state edge_rules;
static week_batch_state edge_week;
static pub_follow_state edge_follow;
static posting_facts_state edge_messages;
static posting_setup_state edge_owners;
static schedule_state edge_schedule;
static posting_ask_access edge_access;
static _Alignas(16) unsigned char edge_scratch[sizeof(posting_watch_scratch)];
static char edge_rendered[POSTING_WATCH_EDGE_TEXT];

static unsigned char *posting_watch_edge_reserve(ev_out *out, uint16_t kind, uint32_t len) {
    posting_watch_edge_sink *sink = out->host;
    if (len > POSTING_WATCH_EDGE_BUF) return NULL;
    sink->active_kind = kind;
    if (kind == EDITORIAL_CALL_REPLY) {
        sink->reply_len = len;
        sink->reply_count += 1u;
        return sink->reply_bytes;
    }
    if (kind == EDITORIAL_IO_BLOB_PART) sink->blob_count += 1u;
    return sink->blob_bytes;
}

static void posting_watch_edge_commit(ev_out *out) {
    posting_watch_edge_sink *sink = out->host;
    call_reply reply;
    core_buf_t out_buf;
    if (sink->active_kind != EDITORIAL_CALL_REPLY || sink->reply_len < CALL_REPLY_BYTES) return;
    memcpy(&reply, sink->reply_bytes, sizeof reply);
    sink->is_error = reply.is_error;
    (void)core_buf_init(&out_buf, edge_rendered, sizeof edge_rendered - 1u);
    if (rows_render(sink->reply_bytes + CALL_REPLY_BYTES, sink->reply_len - CALL_REPLY_BYTES, &out_buf) == ROWS_RENDERED) {
        edge_rendered[out_buf.len] = '\0';
    }
}

static void *posting_watch_edge_scratch(ev_out *out, uint32_t *bytes) {
    posting_watch_edge_sink *sink = out->host;
    *bytes = sink->scratch_bytes;
    return sink->scratch;
}

static void posting_watch_edge_fill_reads(ev_view_read reads[POSTING_WATCH_EDGE_READS]) {
    reads[0] = (ev_view_read){.state = &edge_posts, .bytes = sizeof edge_posts};
    reads[1] = (ev_view_read){.state = &edge_pubs, .bytes = sizeof edge_pubs};
    reads[2] = (ev_view_read){.state = &edge_drafting, .bytes = sizeof edge_drafting};
    reads[3] = (ev_view_read){.state = &edge_alerts, .bytes = sizeof edge_alerts};
    reads[4] = (ev_view_read){.state = &edge_marks, .bytes = sizeof edge_marks};
    reads[5] = (ev_view_read){.state = &edge_content, .bytes = sizeof edge_content};
    reads[6] = (ev_view_read){.state = &edge_rules, .bytes = sizeof edge_rules};
    reads[7] = (ev_view_read){.state = &edge_week, .bytes = sizeof edge_week};
    reads[8] = (ev_view_read){.state = &edge_follow, .bytes = sizeof edge_follow};
    reads[9] = (ev_view_read){.state = &edge_messages, .bytes = sizeof edge_messages};
    reads[10] = (ev_view_read){.state = &edge_owners, .bytes = sizeof edge_owners};
    reads[11] = (ev_view_read){.state = &edge_schedule, .bytes = sizeof edge_schedule};
    reads[12] = (ev_view_read){.state = &edge_access, .bytes = sizeof edge_access};
}

static void posting_watch_edge_reset_states(void) {
    posts_init(&edge_posts);
    memset(&edge_pubs, 0, sizeof edge_pubs);
    drafting_init(&edge_drafting);
    posting_alerts_init(&edge_alerts);
    pub_marks_init(&edge_marks);
    memset(&edge_content, 0, sizeof edge_content);
    rules_state_init(&edge_rules);
    week_batch_init(&edge_week);
    pub_follow_init(&edge_follow);
    memset(&edge_messages, 0, sizeof edge_messages);
    memset(&edge_owners, 0, sizeof edge_owners);
    schedule_init(&edge_schedule);
    posting_ask_init(&edge_access);
}

static const ev_out_ops posting_watch_edge_out_ops = {
    .reserve = posting_watch_edge_reserve,
    .commit = posting_watch_edge_commit,
    .scratch = posting_watch_edge_scratch,
};

static void posting_watch_edge_run(const ev_view_read reads[POSTING_WATCH_EDGE_READS],
                                   const editorial_posting_answered *event, void *scratch, uint32_t scratch_bytes) {
    ev_view view = {.reads = reads, .read_count = POSTING_WATCH_EDGE_READS};
    ev_head head = {.kind = EDITORIAL_POSTING_ANSWERED, .len = sizeof *event, .time_us = 1800000000000000};
    _Alignas(8) unsigned char payload[sizeof *event];
    ev_out out = {.ops = &posting_watch_edge_out_ops, .host = &edge_sink};
    memset(&edge_sink, 0, sizeof edge_sink);
    edge_rendered[0] = '\0';
    edge_sink.scratch = scratch;
    edge_sink.scratch_bytes = scratch_bytes;
    memcpy(payload, event, sizeof payload);
    posting_watch_module.handlers[0].handle(&view, &head, payload, &out);
}

static void t_watch_missing_or_short_scratch_reports_unavailable(ctest_t *test) {
    static const char expected[] = "Failed: the posting tool is not available; nothing was changed.\n";
    editorial_posting_answered event = {.action = POSTING_TOOL_ALERTS, .outcome = POSTING_OUTCOME_OK};
    event.call.ticket = (call_ticket){.conn = 1u, .person = 1u, .caller = 1u};
    posting_watch_edge_reset_states();
    posting_watch_edge_fill_reads(edge_reads);
    posting_watch_edge_run(edge_reads, &event, NULL, 0u);
    CHECK_EQ_U64(test, edge_sink.reply_count, 1u);
    CHECK_EQ_U64(test, edge_sink.is_error, 1u);
    CHECK_EQ_STR(test, edge_rendered, expected);
    posting_watch_edge_run(edge_reads, &event, edge_scratch, (uint32_t)sizeof(posting_watch_scratch) - 1u);
    CHECK_EQ_U64(test, edge_sink.reply_count, 1u);
    CHECK_EQ_U64(test, edge_sink.is_error, 1u);
    CHECK_EQ_STR(test, edge_rendered, expected);
    event.action = POSTING_TOOL_WHERE;
    posting_watch_edge_run(edge_reads, &event, edge_scratch, (uint32_t)sizeof(posting_watch_scratch) - 1u);
    CHECK_EQ_U64(test, edge_sink.reply_count, 1u);
    CHECK_EQ_U64(test, edge_sink.is_error, 1u);
    CHECK_EQ_STR(test, edge_rendered, expected);
}

static void t_watch_each_missing_table_reports_unavailable(ctest_t *test) {
    static const char expected[] = "Failed: the posting tool is not available; nothing was changed.\n";
    editorial_posting_answered event = {.action = POSTING_TOOL_ALERTS, .outcome = POSTING_OUTCOME_OK};
    event.call.ticket = (call_ticket){.conn = 1u, .person = 1u, .caller = 1u};
    posting_watch_edge_reset_states();
    for (uint32_t missing = 0u; missing < POSTING_WATCH_EDGE_READS; missing++) {
        posting_watch_edge_fill_reads(edge_reads);
        edge_reads[missing].state = NULL;
        event.action = POSTING_TOOL_ALERTS;
        posting_watch_edge_run(edge_reads, &event, edge_scratch, (uint32_t)sizeof(posting_watch_scratch));
        CHECK_EQ_U64(test, edge_sink.reply_count, 1u);
        CHECK_EQ_U64(test, edge_sink.is_error, 1u);
        CHECK_EQ_STR(test, edge_rendered, expected);
        event.action = POSTING_TOOL_WHERE;
        posting_watch_edge_run(edge_reads, &event, edge_scratch, (uint32_t)sizeof(posting_watch_scratch));
        CHECK_EQ_U64(test, edge_sink.reply_count, 1u);
        CHECK_EQ_U64(test, edge_sink.is_error, 1u);
        CHECK_EQ_STR(test, edge_rendered, expected);
    }
}

static void t_watch_empty_answers(ctest_t *test) {
    editorial_posting_answered event = {.action = POSTING_TOOL_ALERTS, .outcome = POSTING_OUTCOME_OK};
    event.call.ticket = (call_ticket){.conn = 1u, .person = 1u, .caller = 1u};
    posting_watch_edge_reset_states();
    posting_watch_edge_fill_reads(edge_reads);
    posting_watch_edge_run(edge_reads, &event, edge_scratch, (uint32_t)sizeof(posting_watch_scratch));
    CHECK_EQ_U64(test, edge_sink.is_error, 0u);
    CHECK_EQ_STR(test, edge_rendered, "alerts: 0 dropped=0\n");
    event.action = POSTING_TOOL_WHERE;
    posting_watch_edge_run(edge_reads, &event, edge_scratch, (uint32_t)sizeof(posting_watch_scratch));
    CHECK_EQ_U64(test, edge_sink.is_error, 0u);
    CHECK_EQ_STR(test, edge_rendered, "where: 00000000000000000000000000000000\n");
}

static void posting_watch_edge_seed_seventeen(uint8_t event_id[EDITORIAL_ID_BYTES]) {
    for (uint8_t item = 1u; item <= 17u; item++) {
        posts_entry *entry = &edge_posts.entries[item - 1u];
        posting_alert_record *alert = &edge_alerts.records[item - 1u];
        *entry = (posts_entry){.revision = 1u, .channel = 1u, .state = EDITORIAL_POST_DRAFT,
                               .updated_us = 1800000000000000 + (int64_t)item};
        entry->post_id[15] = item;
        memcpy(entry->event_id, event_id, EDITORIAL_ID_BYTES);
        *alert = (posting_alert_record){.kind = POSTING_ALERT_DRAFT_WAIT, .channel = 1u,
                                        .active = 1u, .count = 1u, .last_us = 1800000000000000 + (int64_t)item};
        alert->post_id[15] = item;
        alert->subject[15] = item;
    }
    edge_posts.count = 17u;
}

static void t_watch_one_row_over_inline_cap_emits_blob(ctest_t *test) {
    editorial_posting_answered event = {.action = POSTING_TOOL_ALERTS, .outcome = POSTING_OUTCOME_OK};
    event.call.ticket = (call_ticket){.conn = 1u, .person = 1u, .caller = 1u};
    event.event_id[0] = 0x20u;
    event.event_id[15] = 1u;
    posting_watch_edge_reset_states();
    posting_watch_edge_seed_seventeen(event.event_id);
    posting_watch_edge_fill_reads(edge_reads);
    posting_watch_edge_run(edge_reads, &event, edge_scratch, (uint32_t)sizeof(posting_watch_scratch));
    CHECK_EQ_U64(test, edge_sink.blob_count, 1u);
    CHECK(test, strstr(edge_rendered, "alerts: 17 dropped=0\nlist_blob: ") != NULL);
    CHECK(test, strstr(edge_rendered, "more=4 offset=13") != NULL);
    event.action = POSTING_TOOL_WHERE;
    posting_watch_edge_run(edge_reads, &event, edge_scratch, (uint32_t)sizeof(posting_watch_scratch));
    CHECK_EQ_U64(test, edge_sink.blob_count, 1u);
    CHECK(test, strstr(edge_rendered, "where: 20000000000000000000000000000001 rows=17\nlist_blob: ") != NULL);
}

static void posting_watch_edge_seed_where_posts(const uint8_t event_id[EDITORIAL_ID_BYTES], uint8_t wanted_count,
                                               uint8_t foreign_count) {
    uint32_t slot = 0u;
    for (uint8_t item = 1u; item <= wanted_count; item++) {
        posts_entry *entry = &edge_posts.entries[slot];
        *entry = (posts_entry){.revision = 1u, .channel = 1u, .state = EDITORIAL_POST_DRAFT};
        entry->post_id[15] = item;
        memcpy(entry->event_id, event_id, EDITORIAL_ID_BYTES);
        slot += 1u;
    }
    for (uint8_t item = 1u; item <= foreign_count; item++) {
        posts_entry *entry = &edge_posts.entries[slot];
        *entry = (posts_entry){.revision = 1u, .channel = 1u, .state = EDITORIAL_POST_DRAFT};
        entry->post_id[0] = 0x99u;
        entry->post_id[15] = item;
        memset(entry->event_id, 0x44u, EDITORIAL_ID_BYTES);
        slot += 1u;
    }
    edge_posts.count = slot;
}

static void posting_watch_edge_where_rows(ctest_t *test, uint8_t wanted_count, uint8_t foreign_count,
                                          const char *wanted) {
    editorial_posting_answered event = {.action = POSTING_TOOL_WHERE, .outcome = POSTING_OUTCOME_OK};
    uint32_t scratch_bytes = 0u;
    if (sizeof(posting_watch_scratch) > UINT32_MAX) return;
    scratch_bytes = (uint32_t)sizeof(posting_watch_scratch);
    event.call.ticket = (call_ticket){.conn = 1u, .person = 1u, .caller = 1u};
    event.event_id[0] = 0x20u;
    event.event_id[15] = 1u;
    posting_watch_edge_reset_states();
    posting_watch_edge_seed_where_posts(event.event_id, wanted_count, foreign_count);
    posting_watch_edge_fill_reads(edge_reads);
    posting_watch_edge_run(edge_reads, &event, edge_scratch, scratch_bytes);
    CHECK(test, strstr(edge_rendered, wanted) != NULL);
}

static void posting_watch_where_a_page_does_not_start_again_at_its_last_key(ctest_t *test) {
    posting_watch_edge_where_rows(test, 41u, 0u, "rows=41\n");
    posting_watch_edge_where_rows(test, 82u, 0u, "rows=82\n");
}

static void posting_watch_where_a_full_page_of_41_keys_does_not_end_the_list(ctest_t *test) {
    posting_watch_edge_where_rows(test, 42u, 0u, "rows=42\n");
    posting_watch_edge_where_rows(test, 100u, 0u, "rows=100\n");
}

static void posting_watch_where_another_events_post_is_not_shown(ctest_t *test) {
    posting_watch_edge_where_rows(test, 40u, 5u, "rows=40\n");
}

CTEST_SUITE("posting_watch_edges",
            {"missing_or_short_scratch_reports_unavailable", t_watch_missing_or_short_scratch_reports_unavailable},
            {"each_missing_table_reports_unavailable", t_watch_each_missing_table_reports_unavailable},
            {"empty_answers", t_watch_empty_answers},
            {"one_row_over_inline_cap_emits_blob", t_watch_one_row_over_inline_cap_emits_blob},
            {"a_page_does_not_start_again_at_its_last_key",
             posting_watch_where_a_page_does_not_start_again_at_its_last_key},
            {"a_full_page_of_41_keys_does_not_end_the_list",
             posting_watch_where_a_full_page_of_41_keys_does_not_end_the_list},
            {"another_events_post_is_not_shown", posting_watch_where_another_events_post_is_not_shown})
