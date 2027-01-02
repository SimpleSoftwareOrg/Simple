#ifndef SYSTEMS_MONEY_SHARED_MONEY_TILL_DAYS_SRC_MONEY_TILL_DAYS_GLUE_H
#define SYSTEMS_MONEY_SHARED_MONEY_TILL_DAYS_SRC_MONEY_TILL_DAYS_GLUE_H

#include "lib/rt/evcontract/evcontract.h"
#include "systems/money/shared/money_till_days/money_till_days.h"

void money_till_days_table_on_day_set(money_till_days_table *state, const ev_head *head,
                                      const money_costs_day_set *said);

#endif
