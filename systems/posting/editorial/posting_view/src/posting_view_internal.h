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
#include "systems/posting/editorial/posting_left/posting_left.h"
#include "systems/posting/editorial/posting_page/posting_page.h"
#include "systems/posting/editorial/posting_pick/posting_pick.h"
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

__attribute__((warn_unused_result)) bool posting_view_own_pub_has_group(const posting_view_facts *facts, const posts_entry *entry);
__attribute__((warn_unused_result)) uint8_t posting_view_group_of_pub(const posting_view_facts *facts, const publications_record *rec);
__attribute__((warn_unused_result)) uint8_t posting_view_group_of_post(const posting_view_facts *facts, const posts_entry *entry);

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
    uint8_t look_apart;
    uint8_t dedup_on;
    uint8_t reserved[5];
} posting_view_ctx;

void posting_view_on_posting_answered(const ev_view *view, const ev_head *head, const editorial_posting_answered *event, ev_out *out);
void posting_view_send_reply(const posting_reply_io *reply_io, const rows_reply *reply);
void posting_view_on_io_blob_stored(const ev_view *view, const ev_head *head, const io_blob_stored *event, ev_out *out);

__attribute__((warn_unused_result)) const posts_state *posting_view_read_posts(const ev_view *view);
__attribute__((warn_unused_result)) const publications_book *posting_view_read_pubs(const ev_view *view);
__attribute__((warn_unused_result)) const drafting_state *posting_view_read_drafting(const ev_view *view);
__attribute__((warn_unused_result)) const posting_alerts_state *posting_view_read_alerts(const ev_view *view);
__attribute__((warn_unused_result)) const pub_marks_state *posting_view_read_marks(const ev_view *view);
__attribute__((warn_unused_result)) const posting_content_state *posting_view_read_content(const ev_view *view);
__attribute__((warn_unused_result)) const pub_follow_state *posting_view_read_follow(const ev_view *view);
__attribute__((warn_unused_result)) const rules_state *posting_view_read_rules(const ev_view *view);
__attribute__((warn_unused_result)) const week_batch_state *posting_view_read_week_batch(const ev_view *view);
__attribute__((warn_unused_result)) const schedule_state *posting_view_read_schedule(const ev_view *view);
__attribute__((warn_unused_result)) const posting_facts_state *posting_view_read_messages(const ev_view *view);
__attribute__((warn_unused_result)) const posting_setup_state *posting_view_read_owners(const ev_view *view);
__attribute__((warn_unused_result)) const posting_ask_access *posting_view_read_access(const ev_view *view);

__attribute__((warn_unused_result)) unsigned char *posting_view_emit_call_reply(ev_out *out, const call_reply *event, uint32_t tail_bytes);
__attribute__((warn_unused_result)) unsigned char *posting_view_emit_io_blob_part(ev_out *out, const io_blob_part *event, uint32_t tail_bytes);
__attribute__((warn_unused_result)) bool posting_view_emit_io_blob_close(ev_out *out, const io_blob_close *event);

void posting_view_render_waiting(const posting_view_ctx *ctx);
void posting_view_render_show(const posting_view_ctx *ctx);
void posting_view_append_kept(posting_view_buf *buf, const posting_view_ctx *ctx, const posts_entry *entry, core_str_t text);
void posting_view_render_period(const posting_view_ctx *ctx);
void posting_view_render_simple(const posting_view_ctx *ctx);
void posting_view_render_waiting_all(const posting_view_ctx *ctx);
__attribute__((warn_unused_result)) bool posting_view_caller_is_owner(const posting_view_ctx *ctx);
void posting_view_append_messages(posting_view_buf *buf, const posting_view_ctx *ctx);
void posting_view_say_approved(posting_view_buf *buf, const posting_view_ctx *ctx, uint32_t own, uint32_t approved);
void posting_view_say_waiting(posting_view_buf *buf, const posting_view_ctx *ctx);
__attribute__((warn_unused_result)) const posting_ask_outlook *posting_view_after_approve(const posting_view_ctx *ctx, const posts_entry *entry);
void posting_view_say_proposed(posting_view_buf *buf, const posting_view_ctx *ctx, const posts_entry *entry, const posting_ask_outlook *after);
void posting_view_put_due(const posting_view_ctx *ctx, const posts_entry *entry, const publications_record *rec, posting_page_wait_row *row);
__attribute__((warn_unused_result)) bool posting_view_can_approve_post(const posting_view_ctx *ctx, const posts_entry *entry);
void posting_view_note_refused(const posting_view_ctx *ctx, const posts_entry *entry);
void posting_view_fill_wait_entry(const posting_view_ctx *ctx, const posts_entry *entry, posting_page_wait_row *row);
void posting_view_render_show_found(const posting_view_ctx *ctx, const posts_entry *entry, posting_view_buf *reply);
typedef struct posting_view_show_cbs {
    posting_page_place_fn get_place;
    posting_page_ticket_fn get_ticket;
    posting_view_show_fn visit;
    const void *user;
} posting_view_show_cbs;

void posting_view_fill_show_sheet(const posting_view_ctx *ctx, const posts_entry *entry, posting_view_buf *sheet, uint8_t *deed_kind);
void posting_view_visit_show_page(const posting_view_ctx *ctx, posting_view_buf *sheet,
                                  const posting_page_show_input *input, const posting_view_show_cbs *cbs);
void posting_view_render_show_page(const posting_view_ctx *ctx, const posts_entry *entry);
__attribute__((warn_unused_result)) bool posting_view_say_scheduled(posting_view_buf *buf, const posting_view_ctx *ctx);
__attribute__((warn_unused_result)) bool posting_view_put_withdrawn_refusal(const posting_view_ctx *ctx, posting_view_buf *buf);
void posting_view_wait_room(posting_view_scratch *scratch, posting_page_room *room);
__attribute__((warn_unused_result)) bool posting_view_put_week(posting_view_buf *buf, const posting_view_facts *facts, const uint8_t *post_id,
                                                               const char *lead);
__attribute__((warn_unused_result)) uint8_t posting_view_rights_action(const posting_view_ctx *ctx, const char *action);
__attribute__((warn_unused_result)) uint8_t posting_view_rights_buf(const posting_view_ctx *ctx, const posting_view_buf *buf);
__attribute__((warn_unused_result)) uint8_t posting_view_rights_wait_item(const posting_view_ctx *ctx, const posting_order_key *item,
                                                                          const posting_view_buf *row_buf);
__attribute__((warn_unused_result)) uint8_t posting_view_rights_show(const posting_view_ctx *ctx, const posts_entry *entry, const posting_view_buf *sheet);
__attribute__((warn_unused_result)) uint8_t posting_view_rights_refused_schedule(const posting_view_ctx *ctx);
void posting_view_append_rights(const posting_view_ctx *ctx, posting_view_buf *buf, uint8_t missing);

#endif
