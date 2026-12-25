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
#include "systems/posting/editorial/posting_facts/posting_facts.h"
#include "systems/posting/editorial/posting_lines/posting_lines.h"
#include "systems/posting/editorial/posting_order/posting_order.h"
#include "systems/posting/editorial/posting_setup/posting_setup.h"
#include "systems/posting/editorial/posting_view/posting_view.h"
#include "systems/posting/editorial/posts/posts.h"
#include "systems/posting/editorial/schedule/schedule.h"
#include "systems/posting/editorial/week_batch/week_batch.h"
#include "systems/posting/editorial/publications/publications.h"
#include "systems/posting/editorial/pub_marks/pub_marks.h"
#include "systems/posting/editorial/pub_follow/pub_follow.h"
#include "systems/posting/shared/posting_content/posting_content.h"

enum { POSTING_VIEW_MORE_ROOM = 64 };

typedef struct posting_view_ctx {
    const editorial_posting_answered *answer;
    ev_bytes tail;
    posting_view_facts facts;
    posting_view_scratch *scratch;
    ev_out *out;
    int64_t now_us;
} posting_view_ctx;

typedef struct posting_view_pages {
    void (*head)(posting_view_buf *buf, const posting_view_ctx *ctx, size_t total);
    size_t (*rows)(const posting_view_ctx *ctx, size_t offset, size_t cap, posting_view_buf *buf);
    size_t total;
} posting_view_pages;

void posting_view_on_posting_answered(const ev_view *view, const ev_head *head,
                                      const editorial_posting_answered *event, ev_out *out);
void posting_view_on_io_blob_stored(const ev_view *view, const ev_head *head,
                                    const io_blob_stored *event, ev_out *out);

const char *posting_view_pub_word(const posting_view_facts *facts, const publications_channel_view *item);
bool posting_view_put_old_version(posting_view_buf *buf, const posting_view_facts *facts, const posts_entry *entry, const char *lead);
void posting_view_put_post_state(posting_view_buf *buf, const posting_view_facts *facts, const posts_entry *entry);

const posts_state *posting_view_read_posts(const ev_view *view);
const publications_book *posting_view_read_pubs(const ev_view *view);
const drafting_state *posting_view_read_drafting(const ev_view *view);
const posting_alerts_state *posting_view_read_alerts(const ev_view *view);
const pub_marks_state *posting_view_read_marks(const ev_view *view);
const posting_content_state *posting_view_read_content(const ev_view *view);
const pub_follow_state *posting_view_read_follow(const ev_view *view);
const rules_state *posting_view_read_rules(const ev_view *view);
const week_batch_state *posting_view_read_week_batch(const ev_view *view);
const schedule_state *posting_view_read_schedule(const ev_view *view);
const posting_facts_state *posting_view_read_messages(const ev_view *view);
const posting_setup_state *posting_view_read_owners(const ev_view *view);

unsigned char *posting_view_emit_call_reply(ev_out *out, const call_reply *event, uint32_t tail_bytes);
unsigned char *posting_view_emit_io_blob_part(ev_out *out, const io_blob_part *event, uint32_t tail_bytes);
bool posting_view_emit_io_blob_close(ev_out *out, const io_blob_close *event);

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
void posting_view_put_written(posting_view_buf *buf, const posting_view_ctx *ctx, const posts_entry *entry);
void posting_view_put_replaced(posting_view_buf *buf, const posting_view_ctx *ctx);
void posting_view_append_kept(posting_view_buf *buf, const posting_view_ctx *ctx, const posts_entry *entry, core_str_t text);
void posting_view_render_period(const posting_view_ctx *ctx);
void posting_view_render_simple(const posting_view_ctx *ctx);
void posting_view_render_pages(const posting_view_ctx *ctx, const posting_view_pages *pages);
uint32_t posting_view_more_alerts(const posting_view_facts *facts);
void posting_view_more_next(const posting_view_facts *facts, const posting_order_key *cursor, posting_order_key *best);
void posting_view_more_put(posting_view_buf *buf, const posting_view_facts *facts, uint32_t slot);
void posting_view_render_alerts(const posting_view_ctx *ctx);
void posting_view_render_waiting_all(const posting_view_ctx *ctx);
bool posting_view_caller_is_owner(const posting_view_ctx *ctx);
void posting_view_append_messages(posting_view_buf *buf, const posting_view_ctx *ctx);
void posting_view_append_needs(const posting_view_ctx *ctx, posting_view_buf *buf);
bool posting_view_is_watched(const posting_view_facts *facts, uint8_t channel);
void posting_view_put_unseen(posting_view_buf *buf, const posting_view_facts *facts);
void posting_view_put_seen(posting_view_buf *buf, const posting_view_facts *facts, const publications_channel_view *item);
void posting_view_put_follow(posting_view_buf *buf, const posting_view_facts *facts, const publications_channel_view *item);
void posting_view_say_approved(posting_view_buf *buf, const posting_view_ctx *ctx, uint32_t own, uint32_t approved);
void posting_view_say_waiting(posting_view_buf *buf, const posting_view_ctx *ctx);
const posting_ask_outlook *posting_view_after_approve(const posting_view_ctx *ctx, const posts_entry *entry);
void posting_view_say_proposed(posting_view_buf *buf, const posting_view_ctx *ctx, const posts_entry *entry, const posting_ask_outlook *after);
posting_when_plan posting_view_proposal_of(const posting_view_ctx *ctx, const posts_entry *entry);
bool posting_view_is_near(const posting_view_ctx *ctx, const posts_entry *entry);
void posting_view_note_waiting(const posting_view_facts *facts);
bool posting_view_say_scheduled(posting_view_buf *buf, const posting_view_ctx *ctx);
bool posting_view_put_week(posting_view_buf *buf, const posting_view_facts *facts, const uint8_t *post_id, const char *lead);

#endif
