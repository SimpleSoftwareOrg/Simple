#ifndef SYSTEMS_FACTORY_WORK_RUN_RUN_ORDER_RUN_ORDER_H
#define SYSTEMS_FACTORY_WORK_RUN_RUN_ORDER_RUN_ORDER_H

#include <stdbool.h>
#include <stdint.h>

#include "lib/rt/evdecl/evdecl.h"
#include "systems/factory_work/run/catalog/run_catalog.h"
#include "systems/factory_work/run/run_issues/run_issues.h"
#include "systems/factory_work/run/run_ledger/run_ledger.h"

enum { RUN_ORDER_ISSUE_MAX = LISTING_NUMBER_MAX };

typedef struct run_order_choice {
    const run_ledger_row *row;
    uint64_t run_id;
    uint32_t issue;
    uint32_t wall_limit_ms;
    uint8_t answer;
    uint8_t reserved[7];
} run_order_choice;

_Static_assert((int)RUN_ORDER_ISSUE_MAX == (int)LISTING_NUMBER_MAX, "an issue number has eight digits");

extern const ev_module run_order_module;

run_order_choice run_order_choose(const run_ledger_book *book, const run_asked *asked, uint64_t new_id);
bool run_order_frees(const run_ledger_row *row, const run_pull_seen *event);

#endif
