#ifndef SYSTEMS_POSTING_EDITORIAL_POSTING_VIEW_SRC_POSTING_VIEW_INTERNAL_H
#define SYSTEMS_POSTING_EDITORIAL_POSTING_VIEW_SRC_POSTING_VIEW_INTERNAL_H

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#include "lib/base/core/buf.h"
#include "lib/base/core/str.h"
#include "lib/mod/call/catalog/call_catalog.h"
#include "lib/mod/io/catalog/io_catalog.h"
#include "lib/rt/evcontract/evcontract.h"
#include "lib/view/rows/rows.h"
#include "systems/posting/editorial/drafting/drafting.h"
#include "systems/posting/editorial/posting_alerts/posting_alerts.h"
#include "systems/posting/editorial/posting_lines/posting_lines.h"
#include "systems/posting/editorial/posting_setup/posting_setup.h"
#include "systems/posting/editorial/posting_view/posting_view.h"
#include "systems/posting/editorial/posts/posts.h"
#include "systems/posting/editorial/week_batch/week_batch.h"
#include "systems/posting/editorial/publications/publications.h"
#include "systems/posting/editorial/pub_marks/pub_marks.h"
#include "systems/posting/editorial/pub_follow/pub_follow.h"
#include "systems/posting/shared/posting_content/posting_content.h"

enum { POSTING_VIEW_MORE_ROOM = 64 };

static const int64_t POSTING_VIEW_RANK_UNDATED = 1LL << 41;
static const int64_t POSTING_VIEW_RANK_ENDED = 1LL << 42;

typedef struct posting_view_facts {
    const posts_state *posts;
    const publications_book *pubs;
    const drafting_state *drafting;
    const posting_alerts_state *alerts;
    const pub_marks_state *marks;
    const posting_content_state *content;
    const pub_follow_state *follow;
    const rules_state *rules;
    const week_batch_state *week_batch;
    const posting_view_state *messages;
    const posting_setup_state *owners;
    posting_view_order *order;
} posting_view_facts;

typedef struct posting_view_ctx {
    const editorial_posting_answered *answer;
    ev_bytes tail;
    posting_view_facts facts;
    posting_view_scratch *scratch;
    ev_out *out;
    int64_t now_us;
} posting_view_ctx;

typedef struct posting_view_wait_key {
    int64_t stamp_us;
    uint32_t slot;
    uint8_t is_pub;
    uint8_t active;
    uint8_t reserved[2];
    uint8_t item_id[EDITORIAL_ID_BYTES];
    int64_t rank;
} posting_view_wait_key;

typedef struct posting_view_pages {
    void (*head)(posting_view_buf *buf, const posting_view_ctx *ctx, size_t total);
    size_t (*rows)(const posting_view_ctx *ctx, size_t offset, size_t cap, posting_view_buf *buf);
    size_t total;
} posting_view_pages;

typedef struct posting_view_where_key {
    uint32_t slot;
    uint8_t channel;
    char lang[EDITORIAL_LANG_BYTES];
    uint8_t active;
    uint8_t post_id[EDITORIAL_ID_BYTES];
} posting_view_where_key;

void posting_view_on_posting_answered(const ev_view *view, const ev_head *head,
                                      const editorial_posting_answered *event, ev_out *out);
void posting_view_on_io_blob_stored(const ev_view *view, const ev_head *head,
                                    const io_blob_stored *event, ev_out *out);

const posts_state *posting_view_read_posts(const ev_view *view);
const publications_book *posting_view_read_pubs(const ev_view *view);
const drafting_state *posting_view_read_drafting(const ev_view *view);
const posting_alerts_state *posting_view_read_alerts(const ev_view *view);
const pub_marks_state *posting_view_read_marks(const ev_view *view);
const posting_content_state *posting_view_read_content(const ev_view *view);
const pub_follow_state *posting_view_read_follow(const ev_view *view);
const rules_state *posting_view_read_rules(const ev_view *view);
const week_batch_state *posting_view_read_week_batch(const ev_view *view);
const posting_view_state *posting_view_read_messages(const ev_view *view);
const posting_setup_state *posting_view_read_owners(const ev_view *view);

unsigned char *posting_view_emit_call_reply(ev_out *out, const call_reply *event, uint32_t tail_bytes);
unsigned char *posting_view_emit_io_blob_part(ev_out *out, const io_blob_part *event, uint32_t tail_bytes);
bool posting_view_emit_io_blob_close(ev_out *out, const io_blob_close *event);

int64_t posting_names_rank(const posting_view_facts *facts, const posts_entry *entry, int64_t now_utc);
void posting_names_append_tail(posting_view_buf *buf, const posting_view_facts *facts, const posts_entry *entry,
                               const char *channel_label);
bool posting_names_append_time(posting_view_buf *buf, const posting_view_facts *facts, int64_t utc,
                               const char *label);
void posting_names_append_show(posting_view_buf *buf, const posting_view_facts *facts, const posts_entry *entry);
void posting_view_send_text(const posting_view_ctx *ctx, core_str_t text, uint8_t is_error);
bool posting_view_emit_blob(const posting_view_ctx *ctx, const unsigned char *bytes, uint32_t len,
                            uint8_t out_hash[IO_HASH_BYTES]);
void posting_view_put_blob_ref(posting_view_buf *buf, const char *label, const uint8_t hash[IO_HASH_BYTES],
                               uint32_t bytes);

void posting_view_render_waiting(const posting_view_ctx *ctx);
void posting_view_render_show(const posting_view_ctx *ctx);
void posting_view_render_where(const posting_view_ctx *ctx);
void posting_view_append_undrafted(posting_view_buf *buf, const posting_view_facts *facts,
                                   const uint8_t event_id[EDITORIAL_ID_BYTES]);
uint32_t posting_view_drafts_soon(const posting_view_ctx *ctx);
void posting_view_append_kept(posting_view_buf *buf, const posting_view_ctx *ctx, const posts_entry *entry, size_t text_len);
void posting_view_render_period(const posting_view_ctx *ctx);
void posting_view_render_simple(const posting_view_ctx *ctx);
void posting_view_render_pages(const posting_view_ctx *ctx, const posting_view_pages *pages);
void posting_view_render_alerts(const posting_view_ctx *ctx);
void posting_view_render_waiting_all(const posting_view_ctx *ctx);
void posting_view_messages_on_summary(void *state, const ev_head *head, const mail_waiting_for_posting *event);
bool posting_view_caller_is_owner(const posting_view_ctx *ctx);
void posting_view_append_messages(posting_view_buf *buf, const posting_view_ctx *ctx);
void posting_view_append_needs(const posting_view_ctx *ctx, posting_view_buf *buf);
bool posting_view_facts_post_held(const posting_view_facts *facts, const posts_entry *entry,
                                  week_batch_counts *counts);
bool posting_view_facts_pub_id(const posts_entry *entry, uint8_t out[EDITORIAL_ID_BYTES]);
const posting_alert_record *posting_view_missed(const posting_view_facts *facts, const posts_entry *entry);
void posting_view_append_missed(posting_view_buf *buf, const posting_view_facts *facts, const posting_alert_record *missed);
const char *posting_view_pub_word(const posting_view_facts *facts, const publications_channel_view *item);
void posting_view_put_follow(posting_view_buf *buf, const posting_view_facts *facts, const publications_channel_view *item);
void posting_view_put_post_state(posting_view_buf *buf, const posting_view_facts *facts, const posts_entry *entry);
bool posting_view_pub_stopped(const posting_view_facts *facts, const uint8_t pub_id[EDITORIAL_ID_BYTES]);
bool posting_view_append_stopped(posting_view_buf *buf, const posting_view_facts *facts,
                                 const uint8_t pub_id[EDITORIAL_ID_BYTES]);
void posting_view_append_held_reason(posting_view_buf *buf, const week_batch_counts *counts);
void posting_view_say_approved(posting_view_buf *buf, const posting_view_ctx *ctx, uint32_t own, uint32_t approved);
bool posting_view_say_scheduled(posting_view_buf *buf, const posting_view_ctx *ctx);

void posting_view_put_alert_reason(posting_view_buf *buf, const posting_view_facts *facts, const posting_alert_record *record);
void posting_view_put_alert_planned(posting_view_buf *buf, const posting_view_ctx *ctx, const posting_alert_record *record);
void posting_view_put_alert_action(posting_view_buf *buf, const posting_view_facts *facts, const posting_alert_record *record);
void posting_view_put_failed_why(posting_view_buf *buf, const posting_view_facts *facts, const publications_record *rec);
void posting_view_put_lost_plan(posting_view_buf *buf, const posting_view_facts *facts, const posts_entry *entry);

#endif
