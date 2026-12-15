#ifndef SYSTEMS_TRADE_RECIPES_RECIPES_SOLD_SRC_RECIPES_SOLD_PART_H
#define SYSTEMS_TRADE_RECIPES_RECIPES_SOLD_SRC_RECIPES_SOLD_PART_H

#include "lib/rt/evcontract/evcontract.h"
#include "systems/trade/recipes/recipes_sold/recipes_sold.h"

enum { RECIPES_SOLD_SLOT_NIGHT_SOLD = EV_SCOPE_SLOT * EV_SCOPE_KINDS + RECIPES_SOLD_BIND_NIGHT_SOLD };

void recipes_sold_sold_on_night_sold(recipes_sold_book *book, const ev_head *head, const mix_night_sold *event, ev_bytes tail);

#endif
