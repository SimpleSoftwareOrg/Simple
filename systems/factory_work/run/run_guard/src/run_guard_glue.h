#ifndef SYSTEMS_FACTORY_WORK_RUN_RUN_GUARD_SRC_RUN_GUARD_GLUE_H
#define SYSTEMS_FACTORY_WORK_RUN_RUN_GUARD_SRC_RUN_GUARD_GLUE_H

#include <stdbool.h>
#include <stdint.h>

#include "lib/mod/proc/catalog/proc_catalog.h"
#include "lib/rt/evcontract/evcontract.h"
#include "lib/rt/evdecl/evdecl.h"
#include "systems/factory_work/run/catalog/run_catalog.h"
#include "systems/factory_work/run/run_book/run_book.h"
#include "systems/factory_work/run/run_guard/run_guard.h"

void run_guard_table_on_ready(run_guard_table *table, const ev_head *head, const run_patch_ready *event, ev_bytes rows);
void run_guard_on_ready(const ev_view *view, const ev_head *head, const run_patch_ready *event, ev_out *out);
void run_guard_table_on_stored(run_guard_table *table, const ev_head *head, const proc_output_stored *event);
void run_guard_on_exited(const ev_view *view, const ev_head *head, const proc_exited *event, ev_out *out);
void run_guard_on_check(const ev_view *view, const ev_head *head, const run_guard_check *event, ev_out *out);

__attribute__((warn_unused_result)) const run_guard_table *run_guard_read_table(const ev_view *view);
__attribute__((warn_unused_result)) const run_ledger_book *run_guard_read_ledger(const ev_view *view);
__attribute__((warn_unused_result)) unsigned char *run_guard_emit_wanted(ev_out *out, const run_wanted *event, uint32_t tail_bytes);
__attribute__((warn_unused_result)) bool run_guard_emit_check(ev_out *out, const run_guard_check *event);
__attribute__((warn_unused_result)) unsigned char *run_guard_emit_guarded(ev_out *out, const run_patch_guarded *event, uint32_t tail_bytes);

#endif
