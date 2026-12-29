#ifndef SYSTEMS_FACTORY_WORK_RUN_RUN_ISSUES_SRC_RUN_LISTS_GLUE_H
#define SYSTEMS_FACTORY_WORK_RUN_RUN_ISSUES_SRC_RUN_LISTS_GLUE_H

#include <stdbool.h>
#include <stdint.h>

#include "lib/mod/proc/catalog/proc_catalog.h"
#include "lib/rt/evcontract/evcontract.h"
#include "systems/factory_work/run/run_issues/run_issues.h"

__attribute__((warn_unused_result)) const run_lists_slot *run_lists_place(const run_lists_table *table, uint32_t project);
__attribute__((warn_unused_result)) const run_lists_slot *run_lists_step(const run_lists_table *table, uint64_t step_id);
__attribute__((warn_unused_result)) const run_lists_slot *run_lists_open(const run_lists_table *table, uint64_t step_id);

void run_lists_take_exited(const ev_view *view, const proc_exited *event, ev_out *out);
void run_lists_end(const ev_view *view, uint64_t step_id, uint8_t reason, ev_out *out);

#endif
