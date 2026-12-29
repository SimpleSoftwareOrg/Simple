#ifndef SYSTEMS_FACTORY_WORK_RUN_RUN_CONTAINER_SRC_RUN_CONTAINER_GLUE_H
#define SYSTEMS_FACTORY_WORK_RUN_RUN_CONTAINER_SRC_RUN_CONTAINER_GLUE_H

#include <stdbool.h>
#include <stdint.h>

#include "lib/mod/proc/catalog/proc_catalog.h"
#include "lib/rt/evcontract/evcontract.h"
#include "lib/rt/evdecl/evdecl.h"
#include "systems/factory_work/run/catalog/run_catalog.h"
#include "systems/factory_work/run/run_container/run_container.h"
#include "systems/factory_work/run/run_keep/run_keep.h"
#include "systems/factory_work/run/run_ledger/run_ledger.h"

void run_container_on_wanted(const ev_view *view, const ev_head *head, const run_container_wanted *event, ev_out *out);
void run_container_on_stop(const ev_view *view, const ev_head *head, const run_container_stop *event, ev_out *out);

__attribute__((warn_unused_result)) const run_table *run_container_read_table(const ev_view *view);
__attribute__((warn_unused_result)) const run_ledger_book *run_container_read_ledger(const ev_view *view);
__attribute__((warn_unused_result)) unsigned char *run_container_emit_wanted(ev_out *out, const run_wanted *event, uint32_t tail_bytes);
__attribute__((warn_unused_result)) bool run_container_emit_kill(ev_out *out, const proc_kill_wanted *event);

#endif
