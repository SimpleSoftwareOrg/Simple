#ifndef SYSTEMS_POSTING_EDITORIAL_POSTING_WATCH_SRC_POSTING_WATCH_INTERNAL_H
#define SYSTEMS_POSTING_EDITORIAL_POSTING_WATCH_SRC_POSTING_WATCH_INTERNAL_H

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#include "systems/posting/editorial/alert_words/alert_words.h"
#include "systems/posting/editorial/posting_answer_lines/posting_answer_lines.h"
#include "systems/posting/editorial/posting_reply_pages/posting_reply_pages.h"
#include "systems/posting/editorial/posting_watch/posting_watch.h"

enum {
    POSTING_WATCH_SLOT_POST = POSTING_ALERTS_CAP,
    POSTING_WATCH_SLOT_PUB = POSTING_ALERTS_CAP + POSTS_CAP,
    POSTING_WATCH_SLOT_PLANNED = POSTING_ALERTS_CAP + POSTS_CAP + PUBLICATIONS_CAP
};

enum {
    POSTING_WATCH_ROW_ALERT = 0,
    POSTING_WATCH_ROW_DRAFTS_WAIT = 1,
    POSTING_WATCH_ROW_NOT_SENT = 2,
    POSTING_WATCH_ROW_NOWHERE = 3,
    POSTING_WATCH_ROW_HELD_BACK = 4,
    POSTING_WATCH_ROW_LEAVING = 5,
    POSTING_WATCH_ROW_POSTS_HELD = 6,
    POSTING_WATCH_ROW_PLANNED = 7,
    POSTING_WATCH_ROW_PLANNED_UNKNOWN = 8
};

typedef struct posting_watch_work {
    rules_state *plan_room;
    posting_watch_planned *planned;
    posting_watch_counts *counts;
    int64_t *draft_first_utc;
} posting_watch_work;

typedef struct posting_watch_ctx {
    const editorial_posting_answered *answer;
    ev_bytes tail;
    posting_view_facts facts;
    posting_watch_scratch *scratch;
    posting_watch_work work;
    posting_reply_io reply_io;
    int64_t now_us;
} posting_watch_ctx;

typedef struct posting_watch_walk_row {
    const posts_entry *entry;
    const uint8_t *post_id;
    int64_t due_utc;
    int64_t rank;
    int64_t stamp;
    uint32_t slot;
    uint32_t count;
    uint8_t row_kind;
    uint8_t alert_kind;
    uint8_t severity;
    uint8_t channel;
    posting_alert_step step;
    uint8_t has_post;
    uint8_t force_missed;
    uint8_t reserved[6];
    uint8_t item_id[EDITORIAL_ID_BYTES];
} posting_watch_walk_row;

typedef struct posting_watch_walk {
    const posting_watch_ctx *ctx;
    uint32_t phase;
    uint32_t index;
    uint32_t alert_steps;
    uint32_t post_steps;
    uint32_t pub_steps;
    uint32_t planned_steps;
} posting_watch_walk;

void posting_watch_on_posting_answered(const ev_view *view, const ev_head *head,
                                       const editorial_posting_answered *event, ev_out *out);

enum {
    POSTING_WATCH_READ_POSTS = 0,
    POSTING_WATCH_READ_PUBS = 1,
    POSTING_WATCH_READ_DRAFTING = 2,
    POSTING_WATCH_READ_ALERTS = 3,
    POSTING_WATCH_READ_MARKS = 4,
    POSTING_WATCH_READ_CONTENT = 5,
    POSTING_WATCH_READ_RULES = 6,
    POSTING_WATCH_READ_WEEK_BATCH = 7,
    POSTING_WATCH_READ_FOLLOW = 8,
    POSTING_WATCH_READ_MESSAGES = 9,
    POSTING_WATCH_READ_OWNERS = 10,
    POSTING_WATCH_READ_SCHEDULE = 11,
    POSTING_WATCH_READ_ACCESS = 12
};

__attribute__((warn_unused_result)) const posts_state *posting_watch_read_posts(const ev_view *view);
__attribute__((warn_unused_result)) const publications_book *posting_watch_read_pubs(const ev_view *view);
__attribute__((warn_unused_result)) const drafting_state *posting_watch_read_drafting(const ev_view *view);
__attribute__((warn_unused_result)) const posting_alerts_state *posting_watch_read_alerts(const ev_view *view);
__attribute__((warn_unused_result)) const pub_marks_state *posting_watch_read_marks(const ev_view *view);
__attribute__((warn_unused_result)) const posting_content_state *posting_watch_read_content(const ev_view *view);
__attribute__((warn_unused_result)) const rules_state *posting_watch_read_rules(const ev_view *view);
__attribute__((warn_unused_result)) const week_batch_state *posting_watch_read_week_batch(const ev_view *view);
__attribute__((warn_unused_result)) const pub_follow_state *posting_watch_read_follow(const ev_view *view);
__attribute__((warn_unused_result)) const posting_facts_state *posting_watch_read_messages(const ev_view *view);
__attribute__((warn_unused_result)) const posting_setup_state *posting_watch_read_owners(const ev_view *view);
__attribute__((warn_unused_result)) const schedule_state *posting_watch_read_schedule(const ev_view *view);
__attribute__((warn_unused_result)) const posting_ask_access *posting_watch_read_access(const ev_view *view);

__attribute__((warn_unused_result)) unsigned char *posting_watch_emit_call_reply(ev_out *out, const call_reply *event, uint32_t tail_bytes);
__attribute__((warn_unused_result)) unsigned char *posting_watch_emit_io_blob_part(ev_out *out, const io_blob_part *event, uint32_t tail_bytes);
__attribute__((warn_unused_result)) bool posting_watch_emit_io_blob_close(ev_out *out, const io_blob_close *event);

__attribute__((warn_unused_result)) bool posting_watch_alerts_nowhere(const posting_view_facts *facts, const posts_entry *entry);
void posting_watch_put_held_back_alert(posting_view_buf *buf, const posting_view_facts *facts, const posts_entry *entry);
void posting_watch_put_nowhere_alert(posting_view_buf *buf, const posting_view_facts *facts, const posts_entry *entry);
__attribute__((warn_unused_result)) bool posting_watch_is_watched(const posting_view_facts *facts, uint8_t channel);
__attribute__((warn_unused_result)) bool posting_watch_is_leaving(const posting_view_facts *facts, const publications_record *rec);
__attribute__((warn_unused_result)) bool posting_watch_leaving_asks_nothing(const posting_view_facts *facts, const publications_record *rec);
void posting_watch_put_leaving_alert(posting_view_buf *buf, const posting_view_facts *facts, const publications_record *rec);
__attribute__((warn_unused_result)) const uint8_t *posting_watch_event_of(const posting_view_facts *facts, const posting_alert_record *record);

void posting_watch_shut_row(posting_view_buf *buf, const posting_view_facts *facts, const posts_entry *entry, uint8_t channel);
__attribute__((warn_unused_result)) uint8_t posting_watch_opens_first(const posting_view_facts *facts, const posts_entry *entry, uint8_t channel);
__attribute__((warn_unused_result)) bool posting_watch_is_held_item(const posting_view_facts *facts, const publications_record *rec);
__attribute__((warn_unused_result)) uint32_t posting_watch_more_alerts(const posting_watch_ctx *ctx);
void posting_watch_more_put(posting_view_buf *buf, const posting_watch_ctx *ctx, uint32_t slot);
__attribute__((warn_unused_result)) uint32_t posting_watch_rank_planned(const posting_watch_ctx *ctx);
__attribute__((warn_unused_result)) bool posting_watch_planned_is_unknown(uint32_t group);
__attribute__((warn_unused_result)) posting_alert_step posting_watch_planned_step(uint32_t group);
void posting_watch_put_planned_alert(posting_view_buf *buf, const posting_watch_ctx *ctx, uint32_t group);
__attribute__((warn_unused_result)) uint32_t posting_watch_stopped_planned_count(const posting_watch_planned *planned,
                                                                                 const posting_alert_record *record);

__attribute__((warn_unused_result)) int64_t posting_watch_draft_utc(const posting_watch_ctx *ctx, const posts_entry *entry);
__attribute__((warn_unused_result)) int64_t posting_watch_planned_utc(const posting_view_facts *facts, const posts_entry *entry);
void posting_watch_prepare(const posting_watch_ctx *ctx);
void posting_watch_walk_open(posting_watch_walk *walk, const posting_watch_ctx *ctx);
__attribute__((warn_unused_result)) bool posting_watch_walk_next(posting_watch_walk *walk, posting_watch_walk_row *out);

void posting_watch_render_alerts(const posting_watch_ctx *ctx);
void posting_watch_render_where(const posting_watch_ctx *ctx);

#endif
