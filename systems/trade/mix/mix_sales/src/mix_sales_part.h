#ifndef SYSTEMS_TRADE_MIX_MIX_SALES_SRC_MIX_SALES_PART_H
#define SYSTEMS_TRADE_MIX_MIX_SALES_SRC_MIX_SALES_PART_H

#include <stdbool.h>
#include <stdint.h>

#include "lib/rt/evcontract/evcontract.h"
#include "systems/trade/foreign/trade_foreign.h"
#include "systems/trade/mix/mix_sales/mix_sales.h"

__attribute__((warn_unused_result)) uint32_t mix_sales_find(const mix_sales_book *book, uint32_t receipt);
void mix_sales_index_put(mix_sales_book *book, uint32_t receipt, uint32_t row);
void mix_sales_index_drop(mix_sales_book *book, uint32_t receipt);
__attribute__((warn_unused_result)) mix_sales_row *mix_sales_take_row(mix_sales_book *book, uint32_t receipt);
__attribute__((warn_unused_result)) uint32_t mix_sales_item_of(mix_sales_book *book, const char *inventory);
__attribute__((warn_unused_result)) uint8_t mix_sales_hour(int64_t utc);
__attribute__((warn_unused_result)) uint8_t mix_sales_category_slot(const mix_sales_book *book, uint32_t item);
void mix_sales_night_add(mix_sales_book *book, const mix_sales_row *row, const mix_sales_line *line, int64_t sign);
void mix_sales_night_count(mix_sales_book *book, int32_t night, int64_t sign);

void mix_sales_book_on_lines(mix_sales_book *book, const ev_head *head, const mix_put_receipt_lines *event, ev_bytes tail);
void mix_sales_book_on_receipt_set(mix_sales_book *book, const ev_head *head, const money_sales_receipt *event);
void mix_sales_book_on_put_item(mix_sales_book *book, const ev_head *head, const pos_put_item *event);
void mix_sales_book_on_put_item_name(mix_sales_book *book, const ev_head *head, const pos_put_name *event);
void mix_sales_book_on_category_name(mix_sales_book *book, const ev_head *head, const pos_group *event);

#endif
