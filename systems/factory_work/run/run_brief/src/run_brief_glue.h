#ifndef SYSTEMS_FACTORY_WORK_RUN_RUN_BRIEF_SRC_RUN_BRIEF_GLUE_H
#define SYSTEMS_FACTORY_WORK_RUN_RUN_BRIEF_SRC_RUN_BRIEF_GLUE_H

#include <stdbool.h>
#include <stdint.h>

#include "lib/mod/io/catalog/io_catalog.h"
#include "lib/mod/proc/catalog/proc_catalog.h"
#include "lib/rt/evcontract/evcontract.h"
#include "lib/rt/evdecl/evdecl.h"
#include "systems/factory_work/run/catalog/run_catalog.h"
#include "systems/factory_work/run/run_brief/run_brief.h"
#include "systems/factory_work/run/run_keep/run_keep.h"
#include "systems/factory_work/run/run_ledger/run_ledger.h"

__attribute__((warn_unused_result)) const run_brief_table *run_brief_read_briefs(const ev_view *view);
__attribute__((warn_unused_result)) const run_table *run_brief_read_runs(const ev_view *view);
__attribute__((warn_unused_result)) const run_ledger_book *run_brief_read_ledger(const ev_view *view);
__attribute__((warn_unused_result)) unsigned char *run_brief_emit_wanted(ev_out *out, const run_wanted *event, uint32_t tail_bytes);
__attribute__((warn_unused_result)) bool run_brief_emit_failed(ev_out *out, const run_brief_failed *event);
__attribute__((warn_unused_result)) bool run_brief_emit_based(ev_out *out, const run_brief_based *event);
__attribute__((warn_unused_result)) bool run_brief_emit_compose(ev_out *out, const run_brief_compose *event);
__attribute__((warn_unused_result)) unsigned char *run_brief_emit_titled(ev_out *out, const run_brief_titled *event, uint32_t tail_bytes);
__attribute__((warn_unused_result)) bool run_brief_emit_ready(ev_out *out, const run_brief_ready *event);
__attribute__((warn_unused_result)) bool run_brief_emit_clone(ev_out *out, const run_clone_wanted *event);
__attribute__((warn_unused_result)) unsigned char *run_brief_emit_part(ev_out *out, const io_blob_part *event, uint32_t tail_bytes);
__attribute__((warn_unused_result)) bool run_brief_emit_close(ev_out *out, const io_blob_close *event);

__attribute__((warn_unused_result)) bool run_brief_emit_kill(ev_out *out, const proc_kill_wanted *event);
void run_brief_on_stop(const ev_view *view, const ev_head *head, const run_container_stop *event, ev_out *out);
void run_brief_on_wanted(const ev_view *view, const ev_head *head, const run_brief_wanted *event, ev_out *out);
void run_brief_on_exited(const ev_view *view, const ev_head *head, const proc_exited *event, ev_out *out);
void run_brief_on_stored(const ev_view *view, const ev_head *head, const proc_output_stored *event, ev_out *out);
void run_brief_on_killed(const ev_view *view, const ev_head *head, const proc_killed *event, ev_out *out);
void run_brief_on_timed_out(const ev_view *view, const ev_head *head, const proc_timed_out *event, ev_out *out);
void run_brief_on_unknown(const ev_view *view, const ev_head *head, const proc_unknown *event, ev_out *out);
void run_brief_on_start_refused(const ev_view *view, const ev_head *head, const proc_start_refused *event, ev_out *out);
void run_brief_on_refused(const ev_view *view, const ev_head *head, const run_refused *event, ev_out *out);
void run_brief_on_lost(const ev_view *view, const ev_head *head, const run_lost *event, ev_out *out);
void run_brief_on_compose(const ev_view *view, const ev_head *head, const run_brief_compose *event, ev_out *out);
void run_brief_on_blob(const ev_view *view, const ev_head *head, const io_blob_stored *event, ev_out *out);

void run_brief_table_on_follows(run_brief_table *briefs, const ev_head *head, const run_follows *event, ev_bytes note);
void run_brief_table_on_wanted(run_brief_table *briefs, const ev_head *head, const run_brief_wanted *event);
void run_brief_table_on_based(run_brief_table *briefs, const ev_head *head, const run_brief_based *event);
void run_brief_table_on_failed(run_brief_table *briefs, const ev_head *head, const run_brief_failed *event);
void run_brief_table_on_stored(run_brief_table *briefs, const ev_head *head, const proc_output_stored *event);
void run_brief_table_on_exited(run_brief_table *briefs, const ev_head *head, const proc_exited *event);
void run_brief_table_on_ready(run_brief_table *briefs, const ev_head *head, const run_brief_ready *event);
void run_brief_table_on_blob(run_brief_table *briefs, const ev_head *head, const io_blob_stored *event);

#endif
