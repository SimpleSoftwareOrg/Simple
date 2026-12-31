#ifndef SYSTEMS_TRADE_MIX_MIX_FREE_SRC_MIX_FREE_PART_H
#define SYSTEMS_TRADE_MIX_MIX_FREE_SRC_MIX_FREE_PART_H

#include "lib/rt/evcontract/evcontract.h"
#include "systems/trade/mix/mix_free/mix_free.h"

void mix_free_book_on_free_set(mix_free_book *book, const ev_head *head, const mix_free_set *event, ev_bytes tail);

#endif
