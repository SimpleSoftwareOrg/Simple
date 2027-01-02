#include <stddef.h>
#include <string.h>

#include "systems/money/shared/money_till_days/src/money_till_days_glue.h"

static void money_till_days_table_thunk_day_set(void *state, const ev_head *head, const unsigned char *payload) {
    money_costs_day_set event;
    memcpy(&event, payload, sizeof event);
    money_till_days_table_on_day_set(state, head, &event);
}

static const ev_fold money_till_days_table_folds[] = {
    {.kind = MONEY_COSTS_DAY_SET, .least = sizeof(money_costs_day_set), .entry = &money_costs_day_set_entry,
     .fold = money_till_days_table_thunk_day_set},
};

static const ev_selector money_till_days_selectors[] = {
    {.name = "money.till_days", .offset = offsetof(money_till_days_state, table),
     .bytes = sizeof(money_till_days_table), .folds = money_till_days_table_folds,
     .fold_count = sizeof money_till_days_table_folds / sizeof money_till_days_table_folds[0]},
};

const ev_module money_till_days_module = {
    .name = "money.till_days",
    .selectors = money_till_days_selectors,
    .selector_count = sizeof money_till_days_selectors / sizeof money_till_days_selectors[0],
    .state_bytes = sizeof(money_till_days_state),
};
