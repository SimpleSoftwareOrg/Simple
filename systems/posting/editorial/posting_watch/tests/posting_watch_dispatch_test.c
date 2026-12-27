#include <string.h>

#include "ctest/ctest.h"
#include "lib/mod/call/catalog/call_catalog.h"
#include "lib/rt/evcontract/evcontract.h"
#include "systems/posting/editorial/posting_view/posting_view.h"
#include "systems/posting/editorial/posting_watch/posting_watch.h"

enum { POSTING_WATCH_DISP_BUF = 131072, POSTING_WATCH_DISP_READS = 13 };

typedef struct posting_watch_disp_sink {
    unsigned char buf[POSTING_WATCH_DISP_BUF];
    uint32_t calls;
    uint32_t commits;
    uint32_t reply_count;
    void *scratch;
    uint32_t scratch_bytes;
} posting_watch_disp_sink;

static posting_watch_disp_sink watch_disp_sink;
static posting_watch_disp_sink view_disp_sink;
static ev_view_read disp_reads[POSTING_WATCH_DISP_READS];
static posts_state disp_posts;
static publications_book disp_pubs;
static drafting_state disp_drafting;
static posting_alerts_state disp_alerts;
static pub_marks_state disp_marks;
static posting_content_state disp_content;
static rules_state disp_rules;
static week_batch_state disp_week;
static pub_follow_state disp_follow;
static posting_facts_state disp_messages;
static posting_setup_state disp_owners;
static schedule_state disp_schedule;
static posting_ask_access disp_access;
static _Alignas(16) unsigned char disp_scratch[sizeof(posting_view_scratch)];

static unsigned char *posting_watch_disp_reserve(ev_out *out, uint16_t kind, uint32_t len) {
    posting_watch_disp_sink *sink = out->host;
    if (len > POSTING_WATCH_DISP_BUF) return NULL;
    sink->calls += 1u;
    if (kind == EDITORIAL_CALL_REPLY) sink->reply_count += 1u;
    return sink->buf;
}

static void posting_watch_disp_commit(ev_out *out) {
    posting_watch_disp_sink *sink = out->host;
    sink->commits += 1u;
}

static void *posting_watch_disp_scratch(ev_out *out, uint32_t *bytes) {
    posting_watch_disp_sink *sink = out->host;
    *bytes = sink->scratch_bytes;
    return sink->scratch;
}

static void posting_watch_disp_fill_reads(ev_view_read reads[POSTING_WATCH_DISP_READS]) {
    reads[0] = (ev_view_read){.state = &disp_posts, .bytes = sizeof disp_posts};
    reads[1] = (ev_view_read){.state = &disp_pubs, .bytes = sizeof disp_pubs};
    reads[2] = (ev_view_read){.state = &disp_drafting, .bytes = sizeof disp_drafting};
    reads[3] = (ev_view_read){.state = &disp_alerts, .bytes = sizeof disp_alerts};
    reads[4] = (ev_view_read){.state = &disp_marks, .bytes = sizeof disp_marks};
    reads[5] = (ev_view_read){.state = &disp_content, .bytes = sizeof disp_content};
    reads[6] = (ev_view_read){.state = &disp_rules, .bytes = sizeof disp_rules};
    reads[7] = (ev_view_read){.state = &disp_week, .bytes = sizeof disp_week};
    reads[8] = (ev_view_read){.state = &disp_follow, .bytes = sizeof disp_follow};
    reads[9] = (ev_view_read){.state = &disp_messages, .bytes = sizeof disp_messages};
    reads[10] = (ev_view_read){.state = &disp_owners, .bytes = sizeof disp_owners};
    reads[11] = (ev_view_read){.state = &disp_schedule, .bytes = sizeof disp_schedule};
    reads[12] = (ev_view_read){.state = &disp_access, .bytes = sizeof disp_access};
}

static void posting_watch_disp_reset(void) {
    memset(&watch_disp_sink, 0, sizeof watch_disp_sink);
    memset(&view_disp_sink, 0, sizeof view_disp_sink);
    watch_disp_sink.scratch = disp_scratch;
    watch_disp_sink.scratch_bytes = sizeof(posting_watch_scratch);
    view_disp_sink.scratch = disp_scratch;
    view_disp_sink.scratch_bytes = sizeof(posting_view_scratch);
}

static void posting_watch_disp_run_pair(const ev_view_read reads[POSTING_WATCH_DISP_READS],
                                        uint8_t action, uint8_t outcome) {
    ev_view view = {.reads = reads, .read_count = POSTING_WATCH_DISP_READS};
    ev_head head = {.kind = EDITORIAL_POSTING_ANSWERED, .len = sizeof(editorial_posting_answered),
                    .time_us = 1800000000000000};
    editorial_posting_answered event = {.action = action, .outcome = outcome};
    _Alignas(8) unsigned char payload[sizeof event];
    ev_out watch_out = {.reserve = posting_watch_disp_reserve, .commit = posting_watch_disp_commit,
                        .scratch = posting_watch_disp_scratch, .host = &watch_disp_sink};
    ev_out view_out = {.reserve = posting_watch_disp_reserve, .commit = posting_watch_disp_commit,
                       .scratch = posting_watch_disp_scratch, .host = &view_disp_sink};
    posting_watch_disp_reset();
    event.call.ticket = (call_ticket){.conn = 1u, .person = 1u, .caller = 1u};
    memcpy(payload, &event, sizeof payload);
    posting_watch_module.handlers[0].handle(&view, &head, payload, &watch_out);
    posting_view_module.handlers[0].handle(&view, &head, payload, &view_out);
}

static void t_watch_and_view_answer_exactly_once_for_every_pair(ctest_t *test) {
    posting_watch_disp_fill_reads(disp_reads);
    for (uint8_t action = 0u; action <= 25u; action++) {
        for (uint8_t outcome = 0u; outcome <= 5u; outcome++) {
            bool is_watch = outcome == POSTING_OUTCOME_OK &&
                            (action == POSTING_TOOL_ALERTS || action == POSTING_TOOL_WHERE);
            posting_watch_disp_run_pair(disp_reads, action, outcome);
            CHECK_EQ_U64(test, watch_disp_sink.reply_count, is_watch ? 1u : 0u);
            CHECK_EQ_U64(test, view_disp_sink.reply_count, is_watch ? 0u : 1u);
            CHECK_EQ_U64(test, watch_disp_sink.reply_count + view_disp_sink.reply_count, 1u);
        }
    }
}

static void t_refused_alerts_and_where_go_to_view_only(ctest_t *test) {
    posting_watch_disp_fill_reads(disp_reads);
    for (uint8_t outcome = 0u; outcome <= 5u; outcome++) {
        if (outcome == POSTING_OUTCOME_OK) continue;
        posting_watch_disp_run_pair(disp_reads, POSTING_TOOL_ALERTS, outcome);
        CHECK_EQ_U64(test, watch_disp_sink.reply_count, 0u);
        CHECK_EQ_U64(test, view_disp_sink.reply_count, 1u);
        posting_watch_disp_run_pair(disp_reads, POSTING_TOOL_WHERE, outcome);
        CHECK_EQ_U64(test, watch_disp_sink.reply_count, 0u);
        CHECK_EQ_U64(test, view_disp_sink.reply_count, 1u);
    }
}

CTEST_SUITE("posting_watch_dispatch",
            {"watch_and_view_answer_exactly_once_for_every_pair", t_watch_and_view_answer_exactly_once_for_every_pair},
            {"refused_alerts_and_where_go_to_view_only", t_refused_alerts_and_where_go_to_view_only})
