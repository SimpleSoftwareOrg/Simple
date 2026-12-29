#ifndef SYSTEMS_FACTORY_WORK_RUN_RUN_PUBLISH_SRC_RUN_PUBLISH_GLUE_H
#define SYSTEMS_FACTORY_WORK_RUN_RUN_PUBLISH_SRC_RUN_PUBLISH_GLUE_H

#include <stdbool.h>
#include <stdint.h>

#include "lib/mod/io/catalog/io_catalog.h"
#include "lib/mod/proc/catalog/proc_catalog.h"
#include "lib/rt/evcontract/evcontract.h"
#include "lib/rt/evdecl/evdecl.h"
#include "systems/factory_work/run/catalog/run_catalog.h"
#include "systems/factory_work/run/run_keep/run_keep.h"
#include "systems/factory_work/run/run_ledger/run_ledger.h"
#include "systems/factory_work/run/run_publish/run_publish.h"

__attribute__((warn_unused_result)) const run_publish_table *run_publish_read_table(const ev_view *view);
__attribute__((warn_unused_result)) const run_table *run_publish_read_runs(const ev_view *view);
__attribute__((warn_unused_result)) const run_ledger_book *run_publish_read_ledger(const ev_view *view);
__attribute__((warn_unused_result)) unsigned char *run_publish_emit_run(ev_out *out, const run_wanted *event, uint32_t tail_bytes);
__attribute__((warn_unused_result)) unsigned char *run_publish_emit_part(ev_out *out, const io_blob_part *event, uint32_t tail_bytes);
__attribute__((warn_unused_result)) bool run_publish_emit_close(ev_out *out, const io_blob_close *event);
__attribute__((warn_unused_result)) bool run_publish_emit_failed(ev_out *out, const run_publish_failed *event);
__attribute__((warn_unused_result)) bool run_publish_emit_found(ev_out *out, const run_publish_found *event);
__attribute__((warn_unused_result)) bool run_publish_emit_published(ev_out *out, const run_published *event);

void run_publish_on_wanted(const ev_view *view, const ev_head *head, const run_publish_wanted *event, ev_out *out);
void run_publish_on_exited(const ev_view *view, const ev_head *head, const proc_exited *event, ev_out *out);
void run_publish_on_stored(const ev_view *view, const ev_head *head, const proc_output_stored *event, ev_out *out);
void run_publish_on_killed(const ev_view *view, const ev_head *head, const proc_killed *event, ev_out *out);
void run_publish_on_timed_out(const ev_view *view, const ev_head *head, const proc_timed_out *event, ev_out *out);
void run_publish_on_unknown(const ev_view *view, const ev_head *head, const proc_unknown *event, ev_out *out);
void run_publish_on_start_refused(const ev_view *view, const ev_head *head, const proc_start_refused *event, ev_out *out);
void run_publish_on_refused(const ev_view *view, const ev_head *head, const run_refused *event, ev_out *out);
void run_publish_on_lost(const ev_view *view, const ev_head *head, const run_lost *event, ev_out *out);
void run_publish_on_blob(const ev_view *view, const ev_head *head, const io_blob_stored *event, ev_out *out);
void run_publish_on_boot(const ev_view *view, const ev_head *head, const ev_started *event, ev_out *out);

void run_publish_table_on_wanted(run_publish_table *table, const ev_head *head, const run_publish_wanted *event);
void run_publish_table_on_asked(run_publish_table *table, const ev_head *head, const run_wanted *event);
void run_publish_table_on_found(run_publish_table *table, const ev_head *head, const run_publish_found *event);
void run_publish_table_on_failed(run_publish_table *table, const ev_head *head, const run_publish_failed *event);
void run_publish_table_on_exited(run_publish_table *table, const ev_head *head, const proc_exited *event);
void run_publish_table_on_blob(run_publish_table *table, const ev_head *head, const io_blob_stored *event);
void run_publish_table_on_published(run_publish_table *table, const ev_head *head, const run_published *event);

#endif
