#ifndef SYSTEMS_FACTORY_WORK_RUN_RUN_RESULT_SRC_RUN_RESULT_GLUE_H
#define SYSTEMS_FACTORY_WORK_RUN_RUN_RESULT_SRC_RUN_RESULT_GLUE_H

#include <stdbool.h>
#include <stdint.h>

#include "lib/mod/proc/catalog/proc_catalog.h"
#include "lib/rt/evcontract/evcontract.h"
#include "lib/rt/evdecl/evdecl.h"
#include "systems/factory_work/run/catalog/run_catalog.h"
#include "systems/factory_work/run/run_result/run_result.h"

__attribute__((warn_unused_result)) const run_result_table *run_result_read_table(const ev_view *view);
__attribute__((warn_unused_result)) unsigned char *run_result_emit_wanted(ev_out *out, const run_wanted *event, uint32_t tail_bytes);
__attribute__((warn_unused_result)) unsigned char *run_result_emit_ready(ev_out *out, const run_patch_ready *event, uint32_t tail_bytes);
__attribute__((warn_unused_result)) bool run_result_emit_failed(ev_out *out, const run_patch_failed *event);
__attribute__((warn_unused_result)) bool run_result_emit_read(ev_out *out, const run_report_read *event);
__attribute__((warn_unused_result)) bool run_result_emit_check(ev_out *out, const run_patch_check *event);

void run_result_on_boot(const ev_view *view, const ev_head *head, const ev_started *event, ev_out *out);
void run_result_on_ended(const ev_view *view, const ev_head *head, const run_agent_ended *event, ev_out *out);
void run_result_on_exited(const ev_view *view, const ev_head *head, const proc_exited *event, ev_out *out);
void run_result_on_check(const ev_view *view, const ev_head *head, const run_patch_check *event, ev_out *out);
void run_result_on_ready(const ev_view *view, const ev_head *head, const run_patch_ready *event, ev_out *out);
void run_result_on_killed(const ev_view *view, const ev_head *head, const proc_killed *event, ev_out *out);
void run_result_on_timed_out(const ev_view *view, const ev_head *head, const proc_timed_out *event, ev_out *out);
void run_result_on_unknown(const ev_view *view, const ev_head *head, const proc_unknown *event, ev_out *out);
void run_result_on_start_refused(const ev_view *view, const ev_head *head, const proc_start_refused *event, ev_out *out);
void run_result_on_refused(const ev_view *view, const ev_head *head, const run_refused *event, ev_out *out);
void run_result_on_lost(const ev_view *view, const ev_head *head, const run_lost *event, ev_out *out);
void run_result_on_tick(const ev_view *view, const ev_head *head, const clock_tick *event, ev_out *out);

void run_result_table_on_ended(run_result_table *table, const ev_head *head, const run_agent_ended *event);
void run_result_table_on_stored(run_result_table *table, const ev_head *head, const proc_output_stored *event);
void run_result_table_on_wanted(run_result_table *table, const ev_head *head, const run_wanted *event);
void run_result_table_on_check(run_result_table *table, const ev_head *head, const run_patch_check *event);
void run_result_table_on_ready(run_result_table *table, const ev_head *head, const run_patch_ready *event);
void run_result_table_on_refused(run_result_table *table, const ev_head *head, const run_refused *event);
void run_result_table_on_failed(run_result_table *table, const ev_head *head, const run_patch_failed *event);
void run_result_table_on_exited(run_result_table *table, const ev_head *head, const proc_exited *event);
void run_result_table_on_killed(run_result_table *table, const ev_head *head, const proc_killed *event);
void run_result_table_on_timed_out(run_result_table *table, const ev_head *head, const proc_timed_out *event);
void run_result_table_on_unknown(run_result_table *table, const ev_head *head, const proc_unknown *event);
void run_result_table_on_start_refused(run_result_table *table, const ev_head *head, const proc_start_refused *event);
void run_result_table_on_lost(run_result_table *table, const ev_head *head, const run_lost *event);
void run_result_table_on_tick(run_result_table *table, const ev_head *head, const clock_tick *event);
void run_result_table_on_wake(run_result_table *table, const ev_head *head, const clock_wake *event);
void run_result_table_on_boot(run_result_table *table, const ev_head *head, const ev_started *event);

#endif
