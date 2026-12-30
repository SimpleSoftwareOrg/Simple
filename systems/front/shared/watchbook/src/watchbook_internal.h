#ifndef SYSTEMS_FRONT_SHARED_WATCHBOOK_SRC_WATCHBOOK_INTERNAL_H
#define SYSTEMS_FRONT_SHARED_WATCHBOOK_SRC_WATCHBOOK_INTERNAL_H

#include "lib/rt/evcontract/evcontract.h"
#include "systems/front/shared/watchbook/watchbook.h"

void watchbook_book_on_watch_began(watchbook_state *book, const ev_head *head, const notify_watch *event, ev_bytes tail);
void watchbook_book_on_watch_over(watchbook_state *book, const ev_head *head, const notify_watch *event, ev_bytes tail);

#endif
