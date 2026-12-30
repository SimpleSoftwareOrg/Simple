#ifndef SYSTEMS_FACTORY_WORK_RUN_RUN_ORDER_RUN_ORDER_H
#define SYSTEMS_FACTORY_WORK_RUN_RUN_ORDER_RUN_ORDER_H

#include <stdbool.h>
#include <stdint.h>

#include "lib/rt/evdecl/evdecl.h"
#include "systems/factory_work/run/catalog/run_catalog.h"
#include "systems/factory_work/run/run_issues/run_issues.h"
#include "systems/factory_work/run/run_ledger/run_ledger.h"

enum { RUN_ORDER_ISSUE_MAX = LISTING_NUMBER_MAX };

typedef struct run_order_ask {
    const run_project_asked *named;
    uint64_t call_seq;
    uint64_t run_id;
    uint32_t project;
    uint32_t issue;
    uint32_t wall_limit_ms;
    uint16_t steps;
    uint8_t given;
    uint8_t verb;
    uint8_t source;
    uint8_t reserved[7];
} run_order_ask;

typedef struct run_order_choice {
    const run_ledger_row *row;
    uint64_t run_id;
    uint32_t project;
    uint32_t issue;
    uint32_t wall_limit_ms;
    uint16_t steps;
    uint8_t answer;
    uint8_t place;
} run_order_choice;

_Static_assert((int)RUN_ORDER_ISSUE_MAX == (int)LISTING_NUMBER_MAX, "an issue number has eight digits");

extern const ev_module run_order_module;

__attribute__((warn_unused_result)) run_order_ask run_order_of_asked(const run_asked *asked);
__attribute__((warn_unused_result)) run_order_ask run_order_of_start(const run_start_asked *asked);
__attribute__((warn_unused_result)) run_order_ask run_order_of_project(const run_project_asked *asked);
__attribute__((warn_unused_result)) run_order_choice run_order_choose(const run_ledger_book *book, const run_order_ask *ask, uint64_t new_id);
__attribute__((warn_unused_result)) run_order_choice run_order_choose_again(const run_ledger_book *book, const run_again_asked *asked, uint64_t new_id);
__attribute__((warn_unused_result)) bool run_order_over(const run_ledger_row *row, uint32_t steps);
__attribute__((warn_unused_result)) bool run_order_frees(const run_ledger_row *row, const run_pull_seen *event);

#endif
