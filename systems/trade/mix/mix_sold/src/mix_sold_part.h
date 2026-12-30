#ifndef SYSTEMS_TRADE_MIX_MIX_SOLD_SRC_MIX_SOLD_PART_H
#define SYSTEMS_TRADE_MIX_MIX_SOLD_SRC_MIX_SOLD_PART_H

#include <stdbool.h>
#include <stdint.h>

#include "lib/rt/evcontract/evcontract.h"
#include "systems/trade/mix/mix_sold/mix_sold.h"

typedef struct mix_sold_pick {
    int32_t night;
    uint8_t final;
} mix_sold_pick;

void mix_sold_book_on_lines(mix_sold_book *book, const ev_head *head, const mix_put_receipt_lines *event, ev_bytes tail);
void mix_sold_book_on_night_sold(mix_sold_book *book, const ev_head *head, const mix_night_sold *event, ev_bytes tail);
void mix_sold_book_on_started(mix_sold_book *book, const ev_head *head, const ev_started *event);
void mix_sold_book_on_clock_tick(mix_sold_book *book, const ev_head *head, const clock_tick *event);
void mix_sold_book_on_clock_wake(mix_sold_book *book, const ev_head *head, const clock_wake *event);

void mix_sold_on_tick(const ev_view *view, const ev_head *head, const clock_tick *event, ev_out *out);
void mix_sold_on_lines(const ev_view *view, const ev_head *head, const mix_put_receipt_lines *event, ev_out *out);
void mix_sold_on_started(const ev_view *view, const ev_head *head, const ev_started *event, ev_out *out);
void mix_sold_on_step_refused(const ev_view *view, const ev_head *head, const ev_step_refused *event, ev_out *out);

__attribute__((warn_unused_result)) const mix_sold_book *mix_sold_read_sold(const ev_view *view);
__attribute__((warn_unused_result)) const mix_sales_book *mix_sold_read_book(const ev_view *view);
__attribute__((warn_unused_result)) bool mix_sold_pick_due(const mix_sold_book *book, int64_t now_s, mix_sold_pick *pick);
__attribute__((warn_unused_result)) unsigned char *mix_sold_emit_night_sold(ev_out *out, const mix_night_sold *event, uint32_t tail_bytes);
__attribute__((warn_unused_result)) bool mix_sold_emit(ev_out *out, const mix_sales_book *sales, const mix_sold_pick *pick, mix_sold_scratch *scratch);

#endif
