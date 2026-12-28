#ifndef SYSTEMS_MONEY_MONEY_COSTS_SRC_COSTS_GLUE_H
#define SYSTEMS_MONEY_MONEY_COSTS_SRC_COSTS_GLUE_H

#include <stdbool.h>
#include <stdint.h>

#include "lib/rt/evcontract/evcontract.h"
#include "systems/money/money/catalog/money_catalog.h"
#include "systems/money/money/costs/costs.h"

void costs_book_on_line_added(costs_book *book, const ev_head *head, const money_costs_line_added *event, ev_bytes tail);
void costs_book_on_line_renamed(costs_book *book, const ev_head *head, const money_costs_line_renamed *event, ev_bytes tail);
void costs_book_on_position_set(costs_book *book, const ev_head *head, const money_costs_position_set *event);
void costs_book_on_rate_set(costs_book *book, const ev_head *head, const money_costs_rate_set *event, ev_bytes tail);
void costs_book_on_person_set(costs_book *book, const ev_head *head, const money_costs_person_set *event);
void costs_book_on_income_vat_set(costs_book *book, const ev_head *head, const money_costs_income_vat_set *event);
void costs_book_on_usual_set(costs_book *book, const ev_head *head, const money_costs_usual_set *event);
void costs_book_on_entry_set(costs_book *book, const ev_head *head, const money_costs_entry_set *event, ev_bytes tail);
void costs_book_on_bill_set(costs_book *book, const ev_head *head, const money_costs_bill_set *event, ev_bytes tail);
void costs_book_on_bill_withdrawn(costs_book *book, const ev_head *head, const money_costs_bill_withdrawn *event, ev_bytes tail);

#endif
