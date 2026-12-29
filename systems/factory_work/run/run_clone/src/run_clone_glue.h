#ifndef SYSTEMS_FACTORY_WORK_RUN_RUN_CLONE_SRC_RUN_CLONE_GLUE_H
#define SYSTEMS_FACTORY_WORK_RUN_RUN_CLONE_SRC_RUN_CLONE_GLUE_H

#include <stdbool.h>
#include <stdint.h>

#include "lib/mod/proc/catalog/proc_catalog.h"
#include "lib/rt/evcontract/evcontract.h"
#include "lib/rt/evdecl/evdecl.h"
#include "systems/factory_work/run/catalog/run_catalog.h"
#include "systems/factory_work/run/run_clone/run_clone.h"
#include "systems/factory_work/run/run_keep/run_keep.h"

__attribute__((warn_unused_result)) const run_clone_table *run_clone_read_clones(const ev_view *view);
__attribute__((warn_unused_result)) const run_table *run_clone_read_runs(const ev_view *view);
__attribute__((warn_unused_result)) unsigned char *run_clone_emit_wanted(ev_out *out, const run_wanted *event, uint32_t tail_bytes);
__attribute__((warn_unused_result)) bool run_clone_emit_failed(ev_out *out, const run_clone_failed *event);
__attribute__((warn_unused_result)) bool run_clone_emit_based(ev_out *out, const run_clone_based *event);
__attribute__((warn_unused_result)) bool run_clone_emit_sized(ev_out *out, const run_clone_sized *event);
__attribute__((warn_unused_result)) bool run_clone_emit_container(ev_out *out, const run_container_wanted *event);
__attribute__((warn_unused_result)) bool run_clone_emit_kill(ev_out *out, const proc_kill_wanted *event);
__attribute__((warn_unused_result)) bool run_clone_emit_check(ev_out *out, const run_clone_check *event);

void run_clone_on_wanted(const ev_view *view, const ev_head *head, const run_clone_wanted *event, ev_out *out);
void run_clone_on_exited(const ev_view *view, const ev_head *head, const proc_exited *event, ev_out *out);
void run_clone_on_stored(const ev_view *view, const ev_head *head, const proc_output_stored *event, ev_out *out);
void run_clone_on_killed(const ev_view *view, const ev_head *head, const proc_killed *event, ev_out *out);
void run_clone_on_timed_out(const ev_view *view, const ev_head *head, const proc_timed_out *event, ev_out *out);
void run_clone_on_unknown(const ev_view *view, const ev_head *head, const proc_unknown *event, ev_out *out);
void run_clone_on_start_refused(const ev_view *view, const ev_head *head, const proc_start_refused *event, ev_out *out);
void run_clone_on_refused(const ev_view *view, const ev_head *head, const run_refused *event, ev_out *out);
void run_clone_on_lost(const ev_view *view, const ev_head *head, const run_lost *event, ev_out *out);
void run_clone_on_stop(const ev_view *view, const ev_head *head, const run_container_stop *event, ev_out *out);
void run_clone_on_check(const ev_view *view, const ev_head *head, const run_clone_check *event, ev_out *out);

void run_clone_table_on_wanted(run_clone_table *clones, const ev_head *head, const run_clone_wanted *event);
void run_clone_table_on_follows(run_clone_table *clones, const ev_head *head, const run_follows *event);
void run_clone_table_on_stored(run_clone_table *clones, const ev_head *head, const proc_output_stored *event);
void run_clone_table_on_based(run_clone_table *clones, const ev_head *head, const run_clone_based *event);
void run_clone_table_on_sized(run_clone_table *clones, const ev_head *head, const run_clone_sized *event);
void run_clone_table_on_failed(run_clone_table *clones, const ev_head *head, const run_clone_failed *event);
void run_clone_table_on_brief_failed(run_clone_table *clones, const ev_head *head, const run_brief_failed *event);
void run_clone_table_on_exited(run_clone_table *clones, const ev_head *head, const proc_exited *event);

#endif
