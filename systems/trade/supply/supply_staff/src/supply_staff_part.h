#ifndef SYSTEMS_TRADE_SUPPLY_SUPPLY_STAFF_SRC_SUPPLY_STAFF_PART_H
#define SYSTEMS_TRADE_SUPPLY_SUPPLY_STAFF_SRC_SUPPLY_STAFF_PART_H

#include <stdbool.h>
#include <stdint.h>

#include "lib/rt/evcontract/evcontract.h"
#include "systems/trade/foreign/trade_foreign.h"
#include "systems/trade/supply/supply_staff/supply_staff.h"

__attribute__((warn_unused_result)) uint16_t supply_staff_find(const supply_staff_book *book, const uint8_t identity[SUPPLY_STAFF_ID_BYTES]);
__attribute__((warn_unused_result)) uint16_t supply_staff_claim(supply_staff_book *book, const uint8_t identity[SUPPLY_STAFF_ID_BYTES]);
__attribute__((warn_unused_result)) bool supply_staff_missed(const supply_staff_book *book, int32_t night);
void supply_staff_count(uint32_t *counter);

void supply_staff_book_on_row_set(supply_staff_book *book, const ev_head *head, const staff_shift_row *event);
void supply_staff_book_on_row_dropped(supply_staff_book *book, const ev_head *head, const staff_row_drop *event);
void supply_staff_book_on_frozen(supply_staff_book *book, const ev_head *head, const staff_frozen *event);
void supply_staff_book_on_event_set(supply_staff_book *book, const ev_head *head, const calendar_event_set *event);
void supply_staff_book_on_event_removed(supply_staff_book *book, const ev_head *head, const calendar_drop_event *event);

#endif
