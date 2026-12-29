#ifndef SYSTEMS_FACTORY_WORK_RUN_RUN_SAID_SRC_RUN_SAID_GLUE_H
#define SYSTEMS_FACTORY_WORK_RUN_RUN_SAID_SRC_RUN_SAID_GLUE_H

#include <stdbool.h>
#include <stdint.h>

#include "lib/mod/io/catalog/io_catalog.h"
#include "lib/mod/proc/catalog/proc_catalog.h"
#include "lib/rt/evcontract/evcontract.h"
#include "lib/rt/evdecl/evdecl.h"
#include "systems/factory_work/run/catalog/run_catalog.h"
#include "systems/factory_work/run/run_said/run_said.h"

__attribute__((warn_unused_result)) const run_said_table *run_said_read_table(const ev_view *view);
__attribute__((warn_unused_result)) const run_table *run_said_read_runs(const ev_view *view);
__attribute__((warn_unused_result)) unsigned char *run_said_emit_part(ev_out *out, const io_blob_part *event, uint32_t tail_bytes);
__attribute__((warn_unused_result)) unsigned char *run_said_emit_wanted(ev_out *out, const run_wanted *event, uint32_t tail_bytes);
__attribute__((warn_unused_result)) bool run_said_emit_close(ev_out *out, const io_blob_close *event);
__attribute__((warn_unused_result)) bool run_said_emit_ready(ev_out *out, const run_said_ready *event);

void run_said_on_blob(const ev_view *view, const ev_head *head, const io_blob_stored *event, ev_out *out);
void run_said_on_stored(const ev_view *view, const ev_head *head, const proc_output_stored *event, ev_out *out);
void run_said_on_exited(const ev_view *view, const ev_head *head, const proc_exited *event, ev_out *out);
void run_said_on_killed(const ev_view *view, const ev_head *head, const proc_killed *event, ev_out *out);
void run_said_on_timed_out(const ev_view *view, const ev_head *head, const proc_timed_out *event, ev_out *out);
void run_said_on_unknown(const ev_view *view, const ev_head *head, const proc_unknown *event, ev_out *out);
void run_said_on_start_refused(const ev_view *view, const ev_head *head, const proc_start_refused *event, ev_out *out);

void run_said_on_refused(const ev_view *view, const ev_head *head, const run_refused *event, ev_out *out);
void run_said_on_lost(const ev_view *view, const ev_head *head, const run_lost *event, ev_out *out);
void run_said_on_boot(const ev_view *view, const ev_head *head, const ev_started *event, ev_out *out);

void run_said_table_on_started(run_said_table *table, const ev_head *head, const proc_started *event);
void run_said_table_on_stored(run_said_table *table, const ev_head *head, const proc_output_stored *event);
void run_said_table_on_exited(run_said_table *table, const ev_head *head, const proc_exited *event);
void run_said_table_on_killed(run_said_table *table, const ev_head *head, const proc_killed *event);
void run_said_table_on_timed_out(run_said_table *table, const ev_head *head, const proc_timed_out *event);
void run_said_table_on_unknown(run_said_table *table, const ev_head *head, const proc_unknown *event);
void run_said_table_on_lost(run_said_table *table, const ev_head *head, const run_lost *event);
void run_said_table_on_close(run_said_table *table, const ev_head *head, const io_blob_close *event);
void run_said_table_on_blob(run_said_table *table, const ev_head *head, const io_blob_stored *event);
void run_said_table_on_ready(run_said_table *table, const ev_head *head, const run_said_ready *event);

#endif
