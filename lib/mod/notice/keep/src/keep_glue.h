#ifndef LIB_MOD_NOTICE_KEEP_SRC_KEEP_GLUE_H
#define LIB_MOD_NOTICE_KEEP_SRC_KEEP_GLUE_H

#include <stdbool.h>
#include <stdint.h>

#include "lib/mod/notice/keep/notice_keep.h"
#include "lib/rt/evcontract/evcontract.h"
#include "lib/rt/evdecl/evdecl.h"

enum {
    KEEP_SLOT_RAISE = EV_SCOPE_SLOT * EV_SCOPE_KINDS + 0,
    KEEP_SLOT_OVER = EV_SCOPE_SLOT * EV_SCOPE_KINDS + 1,
    KEEP_SLOT_KEPT = EV_SCOPE_SLOT * EV_SCOPE_KINDS + 2,
    KEEP_SLOT_CLOSED = EV_SCOPE_SLOT * EV_SCOPE_KINDS + 3,
    KEEP_SLOT_REFUSED = EV_SCOPE_SLOT * EV_SCOPE_KINDS + 4,
    KEEP_SLOT_ANSWERED = EV_SCOPE_SLOT * EV_SCOPE_KINDS + 5,
    KEEP_SLOT_HANDED = EV_SCOPE_SLOT * EV_SCOPE_KINDS + 6,
    KEEP_SLOT_LATER = EV_SCOPE_SLOT * EV_SCOPE_KINDS + 7
};

__attribute__((warn_unused_result)) const notice_book *keep_read_book(const ev_view *view);
__attribute__((warn_unused_result)) const notice_keep_table *keep_read_table(const ev_view *view);
__attribute__((warn_unused_result)) const notice_keep_heard *keep_read_heard(const ev_view *view);
__attribute__((warn_unused_result)) unsigned char *keep_emit_kept(ev_out *out, const notice_kept *event, uint32_t tail_bytes);
__attribute__((warn_unused_result)) bool keep_emit_closed(ev_out *out, const notice_closed *event);
__attribute__((warn_unused_result)) bool keep_emit_refused(ev_out *out, const notice_refused *event);

void keep_on_raise(const ev_view *view, const ev_head *head, const notice_raise *event, ev_out *out);
void keep_on_over(const ev_view *view, const ev_head *head, const notice_over *event, ev_out *out);

void keep_book_on_kept(notice_book *state, const ev_head *head, const notice_kept *event, ev_bytes tail);
void keep_book_on_closed(notice_book *state, const ev_head *head, const notice_closed *event);
void keep_book_on_answered(notice_book *state, const ev_head *head, const notice_answered *event);
void keep_book_on_handed(notice_book *state, const ev_head *head, const notice_handed *event);
void keep_book_on_later(notice_book *state, const ev_head *head, const notice_later *event);

void keep_heard_on_raise(notice_keep_heard *state, const ev_head *head, const notice_raise *event, ev_bytes tail);
void keep_heard_on_over(notice_keep_heard *state, const ev_head *head, const notice_over *event);
void keep_heard_on_kept(notice_keep_heard *state, const ev_head *head, const notice_kept *event);
void keep_heard_on_closed(notice_keep_heard *state, const ev_head *head, const notice_closed *event);
void keep_heard_on_refused(notice_keep_heard *state, const ev_head *head, const notice_refused *event);
void keep_heard_on_step_refused(notice_keep_heard *state, const ev_head *head, const ev_step_refused *event);

#endif
