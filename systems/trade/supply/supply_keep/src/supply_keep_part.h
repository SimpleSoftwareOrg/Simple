#ifndef SYSTEMS_TRADE_SUPPLY_SUPPLY_KEEP_SRC_SUPPLY_KEEP_PART_H
#define SYSTEMS_TRADE_SUPPLY_SUPPLY_KEEP_SRC_SUPPLY_KEEP_PART_H

#include <stdbool.h>
#include <stdint.h>

#include "lib/rt/evcontract/evcontract.h"
#include "systems/trade/foreign/trade_foreign.h"
#include "systems/trade/supply/supply_keep/supply_keep.h"

__attribute__((warn_unused_result)) supply_supplier *supply_keep_supplier(supply_book *book, const char eik[SUPPLY_EIK_BYTES]);
__attribute__((warn_unused_result)) supply_article *supply_keep_article(supply_supplier *supplier, const char code[SUPPLY_CODE_BYTES]);
void supply_keep_add_price(supply_book *book, supply_article *article, const supply_price *price);
void supply_keep_count(uint32_t *counter);

void supply_keep_book_on_supplier_set(supply_book *book, const ev_head *head, const supply_supplier_set *event);
void supply_keep_book_on_article_set(supply_book *book, const ev_head *head, const supply_article_set *event);
void supply_keep_book_on_prices_set(supply_book *book, const ev_head *head, const supply_prices_set *event, ev_bytes tail);
void supply_keep_book_on_lines_set(supply_book *book, const ev_head *head, const invoices_lines_set *event, ev_bytes tail);

#endif
