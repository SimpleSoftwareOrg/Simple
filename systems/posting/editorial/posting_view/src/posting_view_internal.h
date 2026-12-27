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
#include "systems/posting/editorial/posting_answer_lines/posting_answer_lines.h"
#include "systems/posting/editorial/posting_facts/posting_facts.h"
#include "systems/posting/editorial/posting_page/posting_page.h"
#include "systems/posting/editorial/posting_reply_pages/posting_reply_pages.h"
#include "systems/posting/editorial/posting_sheets/posting_sheets.h"
#include "systems/posting/editorial/posting_view/posting_view.h"
#include "systems/posting/editorial/posting_view/posting_view_visit.h"

typedef struct posting_view_show_scratch {
    posting_page_show_work work;
    posting_page_show_input show_input;
    char show_prices[POSTING_PAGE_PRICES_MAX];
} posting_view_show_scratch;

_Static_assert(sizeof(posting_view_show_scratch) <= POSTING_VIEW_LIST_CAP, "show work fits inside list_buf");
_Static_assert(_Alignof(posting_view_show_scratch) <= _Alignof(posting_view_scratch), "show work may lie at the start of the scratch");
_Static_assert(offsetof(posting_view_scratch, list_buf) == 0, "list_buf sits at start of scratch");

typedef struct posting_view_left_index {
    const posting_sheets_viewer *viewer;
    const unsigned char *work;
    uint32_t count;
    uint32_t reserved;
} posting_view_left_index;

void posting_view_left_init(const posting_sheets_viewer *viewer, unsigned char *work, posting_view_left_index *left);
uint8_t posting_view_left_word(const posting_view_left_index *left, const uint8_t post_id[EDITORIAL_ID_BYTES], uint8_t state);
bool posting_view_left_skip(const void *ctx, const uint8_t post_id[EDITORIAL_ID_BYTES]);
bool posting_view_left_key(const posting_view_left_index *left, uint32_t slot, posting_order_key *key);
bool posting_view_own_pub_has_group(const posting_view_facts *facts, const posts_entry *entry);

typedef struct posting_view_ctx {
    const editorial_posting_answered *answer;
    ev_bytes tail;
    posting_view_facts facts;
    posting_view_scratch *scratch;
    posting_page_show_work *show_work;
    posting_page_show_input *show_input;
    char *show_prices;
    const posting_reply_io *reply_io;
    ev_out *out;
    int64_t now_us;
    uint8_t for_page;
    uint8_t dedup_on;
    uint8_t reserved[6];
} posting_view_ctx;

void posting_view_on_posting_answered(const ev_view *view, const ev_head *head,
                                      const editorial_posting_answered *event, ev_out *out);
void posting_view_send_reply(const posting_reply_io *reply_io, const rows_reply *reply);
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
const schedule_state *posting_view_read_schedule(const ev_view *view);
const posting_facts_state *posting_view_read_messages(const ev_view *view);
const posting_setup_state *posting_view_read_owners(const ev_view *view);
const posting_ask_access *posting_view_read_access(const ev_view *view);

unsigned char *posting_view_emit_call_reply(ev_out *out, const call_reply *event, uint32_t tail_bytes);
unsigned char *posting_view_emit_io_blob_part(ev_out *out, const io_blob_part *event, uint32_t tail_bytes);
bool posting_view_emit_io_blob_close(ev_out *out, const io_blob_close *event);

void posting_view_render_waiting(const posting_view_ctx *ctx);
void posting_view_render_show(const posting_view_ctx *ctx);
void posting_view_append_kept(posting_view_buf *buf, const posting_view_ctx *ctx, const posts_entry *entry, core_str_t text);
void posting_view_render_period(const posting_view_ctx *ctx);
void posting_view_render_simple(const posting_view_ctx *ctx);
void posting_view_render_waiting_all(const posting_view_ctx *ctx);
bool posting_view_caller_is_owner(const posting_view_ctx *ctx);
void posting_view_append_messages(posting_view_buf *buf, const posting_view_ctx *ctx);
void posting_view_say_approved(posting_view_buf *buf, const posting_view_ctx *ctx, uint32_t own, uint32_t approved);
void posting_view_say_waiting(posting_view_buf *buf, const posting_view_ctx *ctx);
const posting_ask_outlook *posting_view_after_approve(const posting_view_ctx *ctx, const posts_entry *entry);
void posting_view_say_proposed(posting_view_buf *buf, const posting_view_ctx *ctx, const posts_entry *entry, const posting_ask_outlook *after);
void posting_view_put_due(const posting_view_ctx *ctx, const posts_entry *entry, const publications_record *rec, posting_page_wait_row *row);
bool posting_view_can_approve_post(const posting_view_ctx *ctx, const posts_entry *entry);
void posting_view_note_refused(const posting_view_ctx *ctx, const posts_entry *entry);
void posting_view_fill_wait_entry(const posting_view_ctx *ctx, const posts_entry *entry, posting_page_wait_row *row);
void posting_view_render_show_found(const posting_view_ctx *ctx, const posts_entry *entry, posting_view_buf *reply);
typedef struct posting_view_show_cbs {
    posting_page_place_fn get_place;
    posting_page_ticket_fn get_ticket;
    posting_view_show_fn visit;
    const void *user;
} posting_view_show_cbs;

void posting_view_fill_show_sheet(const posting_view_ctx *ctx, const posts_entry *entry,
                                 posting_view_buf *sheet, uint8_t *deed_kind);
void posting_view_visit_show_page(const posting_view_ctx *ctx, posting_view_buf *sheet,
                                  const posting_page_show_input *input, const posting_view_show_cbs *cbs);
void posting_view_render_show_page(const posting_view_ctx *ctx, const posts_entry *entry);
bool posting_view_say_scheduled(posting_view_buf *buf, const posting_view_ctx *ctx);
void posting_view_wait_room(posting_view_scratch *scratch, posting_page_room *room);
bool posting_view_put_week(posting_view_buf *buf, const posting_view_facts *facts, const uint8_t *post_id, const char *lead);
uint8_t posting_view_rights_action(const posting_view_ctx *ctx, const char *action);
uint8_t posting_view_rights_buf(const posting_view_ctx *ctx, const posting_view_buf *buf);
uint8_t posting_view_rights_wait_item(const posting_view_ctx *ctx, const posting_order_key *item, const posting_view_buf *row_buf);
uint8_t posting_view_rights_show(const posting_view_ctx *ctx, const posts_entry *entry, const posting_view_buf *sheet);
uint8_t posting_view_rights_refused_schedule(const posting_view_ctx *ctx);
void posting_view_append_rights(const posting_view_ctx *ctx, posting_view_buf *buf, uint8_t missing);
uint32_t posting_view_waiting_batch(size_t left);
uint32_t posting_view_waiting_fill(const posting_view_facts *facts, const posting_order_key *cursor, uint32_t wanted);
bool posting_view_waiting_skip(const posting_view_facts *facts, size_t offset, posting_order_key *cursor);
typedef struct posting_view_waiting_out {
    const posting_view_left_index *left;
    posting_order_key *chosen;
    size_t offset;
    size_t total;
    uint32_t rows;
    uint32_t first_rows;
} posting_view_waiting_out;

uint32_t posting_view_waiting_select(const posting_view_facts *facts, const uint8_t *after, posting_view_waiting_out *target);

#endif
