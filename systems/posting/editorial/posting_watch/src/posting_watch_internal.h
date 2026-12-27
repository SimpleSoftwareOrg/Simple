#ifndef SYSTEMS_POSTING_EDITORIAL_POSTING_WATCH_SRC_POSTING_WATCH_INTERNAL_H
#define SYSTEMS_POSTING_EDITORIAL_POSTING_WATCH_SRC_POSTING_WATCH_INTERNAL_H

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#include "systems/posting/editorial/posting_answer_lines/posting_answer_lines.h"
#include "systems/posting/editorial/posting_reply_pages/posting_reply_pages.h"
#include "systems/posting/editorial/posting_watch/posting_watch.h"

typedef struct posting_watch_ctx {
    const editorial_posting_answered *answer;
    ev_bytes tail;
    posting_view_facts facts;
    posting_watch_scratch *scratch;
    posting_reply_io reply_io;
    int64_t now_us;
} posting_watch_ctx;

void posting_watch_on_posting_answered(const ev_view *view, const ev_head *head,
                                       const editorial_posting_answered *event, ev_out *out);

const posts_state *posting_watch_read_posts(const ev_view *view);
const publications_book *posting_watch_read_pubs(const ev_view *view);
const drafting_state *posting_watch_read_drafting(const ev_view *view);
const posting_alerts_state *posting_watch_read_alerts(const ev_view *view);
const pub_marks_state *posting_watch_read_marks(const ev_view *view);
const posting_content_state *posting_watch_read_content(const ev_view *view);
const rules_state *posting_watch_read_rules(const ev_view *view);
const week_batch_state *posting_watch_read_week_batch(const ev_view *view);
const pub_follow_state *posting_watch_read_follow(const ev_view *view);
const posting_facts_state *posting_watch_read_messages(const ev_view *view);
const posting_setup_state *posting_watch_read_owners(const ev_view *view);
const schedule_state *posting_watch_read_schedule(const ev_view *view);

unsigned char *posting_watch_emit_call_reply(ev_out *out, const call_reply *event, uint32_t tail_bytes);
unsigned char *posting_watch_emit_io_blob_part(ev_out *out, const io_blob_part *event, uint32_t tail_bytes);
bool posting_watch_emit_io_blob_close(ev_out *out, const io_blob_close *event);

bool posting_watch_alerts_nowhere(const posting_view_facts *facts, const posts_entry *entry);
void posting_watch_put_held_back_alert(posting_view_buf *buf, const posting_view_facts *facts, const posts_entry *entry);
void posting_watch_put_nowhere_alert(posting_view_buf *buf, const posting_view_facts *facts, const posts_entry *entry);
bool posting_watch_is_watched(const posting_view_facts *facts, uint8_t channel);
bool posting_watch_is_leaving(const posting_view_facts *facts, const publications_record *rec);
void posting_watch_put_leaving_alert(posting_view_buf *buf, const posting_view_facts *facts, const publications_record *rec);
const uint8_t *posting_watch_event_of(const posting_view_facts *facts, const posting_alert_record *record);

uint32_t posting_watch_more_alerts(const posting_watch_ctx *ctx);
void posting_watch_more_next(const posting_watch_ctx *ctx, const posting_order_key *cursor, posting_order_key *best);
void posting_watch_more_put(posting_view_buf *buf, const posting_watch_ctx *ctx, uint32_t slot);
uint32_t posting_watch_rank_planned(const posting_watch_ctx *ctx);
void posting_watch_planned_next(const posting_watch_ctx *ctx, uint32_t first_slot,
                                const posting_order_key *cursor, posting_order_key *best);
void posting_watch_put_planned_alert(posting_view_buf *buf, const posting_watch_ctx *ctx, uint32_t group);
uint32_t posting_watch_stopped_planned_count(const posting_watch_scratch *scratch,
                                             const posting_alert_record *record);
void posting_watch_render_alerts(const posting_watch_ctx *ctx);
void posting_watch_render_where(const posting_watch_ctx *ctx);

#endif
