#ifndef SYSTEMS_TRADE_SUPPLY_SUPPLY_NIGHTS_SRC_SUPPLY_NIGHTS_PART_H
#define SYSTEMS_TRADE_SUPPLY_SUPPLY_NIGHTS_SRC_SUPPLY_NIGHTS_PART_H

#include "lib/rt/evcontract/evcontract.h"
#include "systems/trade/supply/supply_nights/supply_nights.h"

enum { SUPPLY_NIGHTS_SLOT_DRAINED = EV_SCOPE_SLOT * EV_SCOPE_KINDS + SUPPLY_NIGHTS_BIND_DRAINED };

void supply_nights_book_on_drained(supply_nights_book *book, const ev_head *head, const recipes_night_drained *event, ev_bytes tail);

#endif
