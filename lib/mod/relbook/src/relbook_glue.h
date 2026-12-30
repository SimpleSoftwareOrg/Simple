#ifndef LIB_MOD_RELBOOK_SRC_RELBOOK_GLUE_H
#define LIB_MOD_RELBOOK_SRC_RELBOOK_GLUE_H

#include <stdbool.h>
#include <stdint.h>

#include "lib/mod/clock/catalog/clock_catalog.h"
#include "lib/mod/relbook/src/relbook_inner.h"
#include "lib/rt/evcontract/evcontract.h"
#include "lib/rt/evdecl/evdecl.h"

enum {
    RELBOOK_SLOT_ORDERED = EV_SCOPE_SLOT * EV_SCOPE_KINDS + 0,
    RELBOOK_SLOT_PERSON_FOUND = EV_SCOPE_SLOT * EV_SCOPE_KINDS + 1,
    RELBOOK_SLOT_COPY_READY = EV_SCOPE_SLOT * EV_SCOPE_KINDS + 2,
    RELBOOK_SLOT_MOVED = EV_SCOPE_SLOT * EV_SCOPE_KINDS + 3,
    RELBOOK_SLOT_YES_WANTED = EV_SCOPE_SLOT * EV_SCOPE_KINDS + 4,
    RELBOOK_SLOT_AGREED = EV_SCOPE_SLOT * EV_SCOPE_KINDS + 5,
    RELBOOK_SLOT_STOP_ASKED = EV_SCOPE_SLOT * EV_SCOPE_KINDS + 6,
    RELBOOK_SLOT_DIFFERED = EV_SCOPE_SLOT * EV_SCOPE_KINDS + 7,
    RELBOOK_SLOT_STOPPED = EV_SCOPE_SLOT * EV_SCOPE_KINDS + 8,
    RELBOOK_SLOT_ENDED = EV_SCOPE_SLOT * EV_SCOPE_KINDS + 9,
    RELBOOK_SLOT_FROZEN = EV_SCOPE_SLOT * EV_SCOPE_KINDS + 10,
    RELBOOK_SLOT_FIGURES_WANTED = EV_SCOPE_SLOT * EV_SCOPE_KINDS + 11,
    RELBOOK_SLOT_FIGURES = EV_SCOPE_SLOT * EV_SCOPE_KINDS + 12,
    RELBOOK_SLOT_FOUND_LIVE = EV_SCOPE_SLOT * EV_SCOPE_KINDS + 13,
    RELBOOK_SLOT_TICK = EV_SCOPE_SLOT * EV_SCOPE_KINDS + 14,
    RELBOOK_SLOT_WAKE = EV_SCOPE_SLOT * EV_SCOPE_KINDS + 15
};

__attribute__((warn_unused_result)) const relbook_table *relbook_read_table(const ev_view *view);
__attribute__((warn_unused_result)) const relbook_book *relbook_read_book(const ev_view *view);
__attribute__((warn_unused_result)) const relbook_clock *relbook_read_clock(const ev_view *view);
__attribute__((warn_unused_result)) bool relbook_emit_moved(ev_out *out, const release_moved *event);
__attribute__((warn_unused_result)) bool relbook_emit_yes_wanted(ev_out *out, const release_yes_wanted *event);
__attribute__((warn_unused_result)) bool relbook_emit_ended(ev_out *out, const release_ended *event);
__attribute__((warn_unused_result)) bool relbook_emit_figures_wanted(ev_out *out, const release_figures_wanted *event);

void relbook_on_ordered(const ev_view *view, const ev_head *head, const release_ordered *event, ev_out *out);
void relbook_on_person_found(const ev_view *view, const ev_head *head, const release_person_found *event, ev_out *out);
void relbook_on_copy_ready(const ev_view *view, const ev_head *head, const release_copy_ready *event, ev_out *out);
void relbook_on_agreed(const ev_view *view, const ev_head *head, const release_agreed *event, ev_out *out);
void relbook_on_stop_asked(const ev_view *view, const ev_head *head, const release_stop_asked *event, ev_out *out);
void relbook_on_stopped(const ev_view *view, const ev_head *head, const release_stopped *event, ev_out *out);
void relbook_on_frozen(const ev_view *view, const ev_head *head, const release_frozen *event, ev_out *out);
void relbook_on_figures(const ev_view *view, const ev_head *head, const release_figures *event, ev_out *out);
void relbook_on_found_live(const ev_view *view, const ev_head *head, const release_found_live *event, ev_out *out);
void relbook_on_tick(const ev_view *view, const ev_head *head, const clock_tick *event, ev_out *out);
void relbook_on_started(const ev_view *view, const ev_head *head, const ev_started *event, ev_out *out);

void relbook_clock_on_tick(relbook_clock *state, const ev_head *head, const clock_tick *event);
void relbook_clock_on_started(relbook_clock *state, const ev_head *head, const ev_started *event);
void relbook_clock_on_wake(relbook_clock *state, const ev_head *head, const clock_wake *event);

#endif
