#ifndef SYSTEMS_DEMO_SHOP_TILL_ORDERS_SRC_ORDERS_GLUE_H
#define SYSTEMS_DEMO_SHOP_TILL_ORDERS_SRC_ORDERS_GLUE_H

#include <stdbool.h>
#include <stdint.h>

#include "lib/rt/evcontract/evcontract.h"
#include "lib/rt/evdecl/evdecl.h"
#include "systems/demo_shop/till/catalog/till_catalog.h"
#include "systems/demo_shop/till/orders/orders.h"

enum { ORDERS_NO_PLACE = ORDERS_MAX };

typedef struct orders_case {
    const orders_book *book;
    const till_ask *ask;
    const orders_order *order;
    ev_out *out;
    till_answer answer;
    uint32_t price;
    uint32_t held;
} orders_case;

__attribute__((warn_unused_result)) uint32_t orders_place(const orders_book *book);
__attribute__((warn_unused_result)) const orders_line *orders_find_line(const orders_order *order, uint32_t line);
__attribute__((warn_unused_result)) const orders_payment *orders_find_payment(const orders_order *order, uint32_t payment);
__attribute__((warn_unused_result)) bool orders_payment_waits(const orders_order *order);

__attribute__((warn_unused_result)) const orders_book *orders_read_book(const ev_view *view);
__attribute__((warn_unused_result)) bool orders_emit_order_opened(ev_out *out, const till_order_opened *event);
__attribute__((warn_unused_result)) bool orders_emit_line_added(ev_out *out, const till_line_added *event);
__attribute__((warn_unused_result)) bool orders_emit_line_removed(ev_out *out, const till_line_removed *event);
__attribute__((warn_unused_result)) bool orders_emit_payment_opened(ev_out *out, const till_payment_opened *event);
__attribute__((warn_unused_result)) bool orders_emit_money_back(ev_out *out, const till_money_back *event);
__attribute__((warn_unused_result)) bool orders_emit_order_closed(ev_out *out, const till_order_closed *event);
__attribute__((warn_unused_result)) bool orders_emit_answer(ev_out *out, const till_answer *event);

void orders_on_ask(const ev_view *view, const ev_head *head, const till_ask *event, ev_out *out);

void orders_book_on_order_opened(orders_book *state, const ev_head *head, const till_order_opened *event);
void orders_book_on_line_added(orders_book *state, const ev_head *head, const till_line_added *event);
void orders_book_on_line_removed(orders_book *state, const ev_head *head, const till_line_removed *event);
void orders_book_on_payment_opened(orders_book *state, const ev_head *head, const till_payment_opened *event);
void orders_book_on_payment_ended(orders_book *state, const ev_head *head, const till_payment_ended *event);
void orders_book_on_money_back(orders_book *state, const ev_head *head, const till_money_back *event);
void orders_book_on_order_closed(orders_book *state, const ev_head *head, const till_order_closed *event);

#endif
