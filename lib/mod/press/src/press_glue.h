#ifndef LIB_MOD_PRESS_SRC_PRESS_GLUE_H
#define LIB_MOD_PRESS_SRC_PRESS_GLUE_H

#include <stdbool.h>
#include <stdint.h>

#include "lib/mod/call/catalog/call_catalog.h"
#include "lib/mod/clock/catalog/clock_catalog.h"
#include "lib/mod/press/catalog/press_catalog.h"
#include "lib/mod/press/press.h"
#include "lib/rt/evcontract/evcontract.h"
#include "lib/rt/evdecl/evdecl.h"

enum {
    PRESS_SLOT_ASKED = EV_SCOPE_SLOT * EV_SCOPE_KINDS + 0,
    PRESS_SLOT_ANSWERED = EV_SCOPE_SLOT * EV_SCOPE_KINDS + 1,
    PRESS_SLOT_REPLY = EV_SCOPE_SLOT * EV_SCOPE_KINDS + 2,
    PRESS_SLOT_TICK = EV_SCOPE_SLOT * EV_SCOPE_KINDS + 3,
    PRESS_SLOT_REQUEST_1 = EV_SCOPE_SLOT * EV_SCOPE_KINDS + 4,
    PRESS_SLOT_REQUEST_2 = EV_SCOPE_SLOT * EV_SCOPE_KINDS + 5,
    PRESS_SLOT_REQUEST_3 = EV_SCOPE_SLOT * EV_SCOPE_KINDS + 6,
    PRESS_SLOT_REQUEST_4 = EV_SCOPE_SLOT * EV_SCOPE_KINDS + 7,
    PRESS_SLOT_REQUEST_5 = EV_SCOPE_SLOT * EV_SCOPE_KINDS + 8,
    PRESS_SLOT_REQUEST_6 = EV_SCOPE_SLOT * EV_SCOPE_KINDS + 9,
    PRESS_SLOT_REQUEST_7 = EV_SCOPE_SLOT * EV_SCOPE_KINDS + 10,
    PRESS_SLOT_REQUEST_8 = EV_SCOPE_SLOT * EV_SCOPE_KINDS + 11,
    PRESS_SLOT_REQUEST_9 = EV_SCOPE_SLOT * EV_SCOPE_KINDS + 12,
    PRESS_SLOT_REQUEST_10 = EV_SCOPE_SLOT * EV_SCOPE_KINDS + 13,
    PRESS_SLOT_REQUEST_11 = EV_SCOPE_SLOT * EV_SCOPE_KINDS + 14,
    PRESS_SLOT_REQUEST_12 = EV_SCOPE_SLOT * EV_SCOPE_KINDS + 15,
    PRESS_SLOT_REQUEST_13 = EV_SCOPE_SLOT * EV_SCOPE_KINDS + 16,
    PRESS_SLOT_REQUEST_14 = EV_SCOPE_SLOT * EV_SCOPE_KINDS + 17,
    PRESS_SLOT_REQUEST_15 = EV_SCOPE_SLOT * EV_SCOPE_KINDS + 18,
    PRESS_SLOT_REQUEST_16 = EV_SCOPE_SLOT * EV_SCOPE_KINDS + 19,
    PRESS_SLOT_WAKE = EV_SCOPE_SLOT * EV_SCOPE_KINDS + 20
};

__attribute__((warn_unused_result)) const press_settings *press_read_settings(const ev_view *view);
__attribute__((warn_unused_result)) const press_book *press_read_book(const ev_view *view);
__attribute__((warn_unused_result)) bool press_emit_answered(ev_out *out, const press_answered *event);
__attribute__((warn_unused_result)) unsigned char *press_emit_slot(ev_out *out, const ev_view *view, uint16_t slot, uint32_t bytes);

__attribute__((warn_unused_result)) bool press_book_configured(const press_book *book);
__attribute__((warn_unused_result)) press_status press_status_of_outcome(uint8_t outcome);
__attribute__((warn_unused_result)) bool press_number_nonzero(const uint8_t number[PRESS_NUMBER_BYTES]);
__attribute__((warn_unused_result)) bool press_asked_sound(const press_asked *event, const unsigned char *tail, uint32_t tail_bytes);
__attribute__((warn_unused_result)) bool press_answered_sound(const press_answered *event);
__attribute__((warn_unused_result)) uint32_t press_find_number(const press_book *book, const uint8_t number[PRESS_NUMBER_BYTES]);
void press_mark_of(uint8_t mark[PRESS_MARK_BYTES], const press_wanted *wanted);
__attribute__((warn_unused_result)) bool press_taken(const press_book *book, const press_asked *event);
__attribute__((warn_unused_result)) uint32_t press_find_conn(const press_book *book, uint64_t conn);
__attribute__((warn_unused_result)) const press_rule *press_find_rule(const press_settings *settings, uint16_t family, uint16_t action);

__attribute__((warn_unused_result)) clockwake_need press_need_view(const ev_view *view, int64_t time_us);
__attribute__((warn_unused_result)) clockwake_need press_need_opened(const press_book *book, int64_t time_us);
__attribute__((warn_unused_result)) clockwake_need press_need_settled(const press_book *book, uint32_t slot, int64_t time_us);
__attribute__((warn_unused_result)) clockwake_need press_need_ticked(const press_book *book, int64_t time_us);
__attribute__((warn_unused_result)) bool press_row_over(const press_book *book, const press_row *row, int64_t time_us);

void press_on_asked(const ev_view *view, const ev_head *head, const press_asked *event, ev_out *out);
void press_on_reply(const ev_view *view, const ev_head *head, const call_reply *event, ev_out *out);
void press_on_tick(const ev_view *view, const ev_head *head, const clock_tick *event, ev_out *out);
void press_on_started(const ev_view *view, const ev_head *head, const ev_started *event, ev_out *out);

void press_book_on_asked(press_book *state, const ev_head *head, const press_asked *event, ev_bytes tail);
void press_book_on_answered(press_book *state, const ev_head *head, const press_answered *event);
void press_book_on_reply(press_book *state, const ev_head *head, const call_reply *event, ev_bytes tail);
void press_book_on_tick(press_book *state, const ev_head *head, const clock_tick *event);
void press_book_on_started(press_book *state, const ev_head *head, const ev_started *event);
void press_book_on_wake(press_book *state, const ev_head *head, const clock_wake *event);

#endif
