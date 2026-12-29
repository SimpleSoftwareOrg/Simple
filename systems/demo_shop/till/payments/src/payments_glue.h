#ifndef SYSTEMS_DEMO_SHOP_TILL_PAYMENTS_SRC_PAYMENTS_GLUE_H
#define SYSTEMS_DEMO_SHOP_TILL_PAYMENTS_SRC_PAYMENTS_GLUE_H

#include <stdbool.h>
#include <stdint.h>

#include "lib/mod/clock/catalog/clockwake.h"
#include "lib/mod/outcall/catalog/outcall_catalog.h"
#include "lib/rt/evcontract/evcontract.h"
#include "lib/rt/evdecl/evdecl.h"
#include "systems/demo_shop/till/catalog/till_catalog.h"
#include "systems/demo_shop/till/payments/payments.h"

enum { PAYMENTS_NO_PLACE = PAYMENTS_MAX };

typedef struct payments_arg {
    uint32_t order;
    uint32_t cents;
    uint8_t reserved[OUTCALL_ARG_BYTES - 8];
} payments_arg;

_Static_assert(sizeof(payments_arg) == OUTCALL_ARG_BYTES, "a call to the payment service carries 56 bytes");

__attribute__((warn_unused_result)) payments_book *payments_begin(const ev_view *view, ev_out *out);
__attribute__((warn_unused_result)) uint32_t payments_place(const payments_book *book, uint32_t payment);
__attribute__((warn_unused_result)) uint32_t payments_next_due(const payments_book *book);
__attribute__((warn_unused_result)) bool payments_waits_for(const payments_item *item, uint16_t operation);
__attribute__((warn_unused_result)) bool payments_send_request(ev_out *out, const ev_head *head, const outcall_go *event, const payments_item *item);
__attribute__((warn_unused_result)) outcall_result payments_result_of(const outcall_answered *event);

__attribute__((warn_unused_result)) const payments_book *payments_read_book(const ev_view *view);
__attribute__((warn_unused_result)) bool payments_emit_payment_ended(ev_out *out, const till_payment_ended *event);
__attribute__((warn_unused_result)) bool payments_emit_outcall_want(ev_out *out, const outcall_want *event);
__attribute__((warn_unused_result)) unsigned char *payments_emit_outcall_request(ev_out *out, const outcall_request *event, uint32_t tail_bytes);
__attribute__((warn_unused_result)) bool payments_emit_outcall_result(ev_out *out, const outcall_result *event);
__attribute__((warn_unused_result)) bool payments_emit_payment_unclear(ev_out *out, const till_payment_unclear *event);

void payments_on_payment_opened(const ev_view *view, const ev_head *head, const till_payment_opened *event, ev_out *out);
void payments_on_clock_tick(const ev_view *view, const ev_head *head, const clock_tick *event, ev_out *out);
void payments_on_outcall_go(const ev_view *view, const ev_head *head, const outcall_go *event, ev_out *out);
void payments_on_outcall_answered(const ev_view *view, const ev_head *head, const outcall_answered *event, ev_out *out);
void payments_on_outcall_done(const ev_view *view, const ev_head *head, const outcall_done *event, ev_out *out);
void payments_on_started(const ev_view *view, const ev_head *head, const ev_started *event, ev_out *out);

void payments_book_on_payment_opened(payments_book *state, const ev_head *head, const till_payment_opened *event);
void payments_book_on_outcall_want(payments_book *state, const ev_head *head, const outcall_want *event);
void payments_book_on_payment_unclear(payments_book *state, const ev_head *head, const till_payment_unclear *event);
void payments_book_on_payment_ended(payments_book *state, const ev_head *head, const till_payment_ended *event);
void payments_book_on_clock_tick(payments_book *state, const ev_head *head, const clock_tick *event);
void payments_book_on_clock_wake(payments_book *state, const ev_head *head, const clock_wake *event);
void payments_book_on_started(payments_book *state, const ev_head *head, const ev_started *event);

#endif
