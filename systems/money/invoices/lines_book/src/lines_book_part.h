#ifndef SYSTEMS_MONEY_INVOICES_LINES_BOOK_SRC_LINES_BOOK_PART_H
#define SYSTEMS_MONEY_INVOICES_LINES_BOOK_SRC_LINES_BOOK_PART_H

#include "lib/rt/evcontract/evcontract.h"
#include "systems/money/invoices/lines_book/lines_book.h"

void lines_book_lines_on_lines_set(lines_book_book *book, const ev_head *head, const invoices_lines_set *event, ev_bytes tail);

#endif
