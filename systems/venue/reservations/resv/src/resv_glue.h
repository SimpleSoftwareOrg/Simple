#ifndef SYSTEMS_VENUE_RESERVATIONS_RESV_SRC_RESV_GLUE_H
#define SYSTEMS_VENUE_RESERVATIONS_RESV_SRC_RESV_GLUE_H

#include <stdbool.h>
#include <stdint.h>

#include "lib/mod/clock/catalog/clock_catalog.h"
#include "lib/mod/clock/catalog/clockwake.h"
#include "lib/rt/evcontract/evcontract.h"
#include "systems/venue/reservations/catalog/reservations_catalog.h"
#include "systems/venue/reservations/resv/resv.h"
#include "systems/venue/reservations/resv/src/resv_part.h"

__attribute__((warn_unused_result)) const resv_book *resv_read_book(const ev_view *view);
__attribute__((warn_unused_result)) unsigned char *resv_emit_set(ev_out *out, const reservations_core *event, uint32_t tail_bytes);
__attribute__((warn_unused_result)) unsigned char *resv_emit_text_set(ev_out *out, const reservations_text_set *event, uint32_t tail_bytes);
__attribute__((warn_unused_result)) bool resv_emit_cancelled_at(ev_out *out, const reservations_cancelled *event);
__attribute__((warn_unused_result)) bool resv_emit_removed(ev_out *out, const reservations_removal *event);
__attribute__((warn_unused_result)) bool resv_emit_changed_outside(ev_out *out, const reservations_outside *event);
__attribute__((warn_unused_result)) bool resv_emit_applied(ev_out *out, const reservations_outcome *event);
__attribute__((warn_unused_result)) bool resv_emit_failed(ev_out *out, const reservations_outcome *event);
__attribute__((warn_unused_result)) bool resv_emit_rejected(ev_out *out, const reservations_rejected *event);

void resv_on_put(const ev_view *view, const ev_head *head, const reservations_core *event, ev_out *out);
void resv_on_put_cancelled(const ev_view *view, const ev_head *head, const reservations_cancelled *event, ev_out *out);
void resv_on_drop(const ev_view *view, const ev_head *head, const reservations_removal *event, ev_out *out);
void resv_on_apply(const ev_view *view, const ev_head *head, const reservations_outcome *event, ev_out *out);
void resv_on_fail(const ev_view *view, const ev_head *head, const reservations_outcome *event, ev_out *out);
void resv_on_clock_tick(const ev_view *view, const ev_head *head, const clock_tick *event, ev_out *out);
void resv_on_started(const ev_view *view, const ev_head *head, const ev_started *event, ev_out *out);
void resv_on_requested(const ev_view *view, const ev_head *head, const reservations_requested *event, ev_out *out);
__attribute__((warn_unused_result)) const resv_entry *resv_next_incomplete(const resv_book *book, uint32_t after);
__attribute__((warn_unused_result)) clockwake_need resv_need_of(bool owed);

void resv_book_on_set(resv_book *state, const ev_head *head, const reservations_core *event, ev_bytes tail);
void resv_book_on_text_set(resv_book *state, const ev_head *head, const reservations_text_set *event, ev_bytes tail);
void resv_book_on_cancelled_at(resv_book *state, const ev_head *head, const reservations_cancelled *event);
void resv_book_on_removed(resv_book *state, const ev_head *head, const reservations_removal *event);
void resv_book_on_changed_outside(resv_book *state, const ev_head *head, const reservations_outside *event);
void resv_book_on_requested(resv_book *state, const ev_head *head, const reservations_requested *event, ev_bytes tail);
void resv_book_on_applied(resv_book *state, const ev_head *head, const reservations_outcome *event);
void resv_book_on_failed(resv_book *state, const ev_head *head, const reservations_outcome *event);
void resv_book_on_change_forgotten(resv_book *state, const ev_head *head, const reservations_forgotten *event);
void resv_book_on_rejected(resv_book *state, const ev_head *head, const reservations_rejected *event);
void resv_book_on_clock_tick(resv_book *state, const ev_head *head, const clock_tick *event);
void resv_book_on_started(resv_book *state, const ev_head *head, const ev_started *event);
void resv_book_on_clock_wake(resv_book *state, const ev_head *head, const clock_wake *event);

#endif
