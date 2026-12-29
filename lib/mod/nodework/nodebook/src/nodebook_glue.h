#ifndef LIB_MOD_NODEWORK_NODEBOOK_SRC_NODEBOOK_GLUE_H
#define LIB_MOD_NODEWORK_NODEBOOK_SRC_NODEBOOK_GLUE_H

#include <stdbool.h>
#include <stdint.h>

#include "lib/mod/nodework/catalog/nodebook_book.h"
#include "lib/mod/nodework/catalog/nodework_catalog.h"
#include "lib/mod/nodework/nodebook/nodebook.h"
#include "lib/rt/evcontract/evcontract.h"
#include "lib/rt/evdecl/evdecl.h"

enum {
    NODEBOOK_SLOT_JOB_WANTED = EV_SCOPE_SLOT * EV_SCOPE_KINDS + 0,
    NODEBOOK_SLOT_REPORT = EV_SCOPE_SLOT * EV_SCOPE_KINDS + 1,
    NODEBOOK_SLOT_REFUSED = EV_SCOPE_SLOT * EV_SCOPE_KINDS + 2,
    NODEBOOK_SLOT_NODE_CHANGED = EV_SCOPE_SLOT * EV_SCOPE_KINDS + 3,
    NODEBOOK_SLOT_PLACED = EV_SCOPE_SLOT * EV_SCOPE_KINDS + 4,
    NODEBOOK_SLOT_ENDED = EV_SCOPE_SLOT * EV_SCOPE_KINDS + 5,
    NODEBOOK_SLOT_NOT_STARTED = EV_SCOPE_SLOT * EV_SCOPE_KINDS + 6,
    NODEBOOK_SLOT_JOB_DROPPED = EV_SCOPE_SLOT * EV_SCOPE_KINDS + 7,
    NODEBOOK_SLOT_WANT = EV_SCOPE_SLOT * EV_SCOPE_KINDS + 8,
    NODEBOOK_SLOT_LOOK = EV_SCOPE_SLOT * EV_SCOPE_KINDS + 9
};

enum { NODEBOOK_ORDERS_MOST = 2 * NODEWORK_TRIES_MOST };

__attribute__((warn_unused_result)) const nodebook_state *nodebook_read_book(const ev_view *view);
__attribute__((warn_unused_result)) bool nodebook_emit_want(ev_out *out, const nodework_want *event);
__attribute__((warn_unused_result)) bool nodebook_emit_ended(ev_out *out, const nodework_ended *event);
__attribute__((warn_unused_result)) bool nodebook_emit_not_started(ev_out *out, const nodework_not_started *event);
__attribute__((warn_unused_result)) bool nodebook_emit_job_dropped(ev_out *out, const nodework_job_dropped *event);
__attribute__((warn_unused_result)) bool nodebook_emit_look(ev_out *out, const nodework_look *event);

void nodebook_on_job_wanted(const ev_view *view, const ev_head *head, const nodework_job_wanted *event, ev_out *out);
void nodebook_on_report(const ev_view *view, const ev_head *head, const nodework_report *event, ev_out *out);
void nodebook_on_refused(const ev_view *view, const ev_head *head, const nodework_refused *event, ev_out *out);
void nodebook_on_node_changed(const ev_view *view, const ev_head *head, const nodework_node_changed *event, ev_out *out);
void nodebook_on_placed(const ev_view *view, const ev_head *head, const nodework_placed *event, ev_out *out);
void nodebook_on_ended(const ev_view *view, const ev_head *head, const nodework_ended *event, ev_out *out);
void nodebook_on_not_started(const ev_view *view, const ev_head *head, const nodework_not_started *event, ev_out *out);
void nodebook_on_started(const ev_view *view, const ev_head *head, const ev_started *event, ev_out *out);

#endif
