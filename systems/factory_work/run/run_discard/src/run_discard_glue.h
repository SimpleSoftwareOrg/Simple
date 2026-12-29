#ifndef SYSTEMS_FACTORY_WORK_RUN_RUN_DISCARD_SRC_RUN_DISCARD_GLUE_H
#define SYSTEMS_FACTORY_WORK_RUN_RUN_DISCARD_SRC_RUN_DISCARD_GLUE_H

#include <stdbool.h>
#include <stdint.h>

#include "lib/mod/proc/catalog/proc_catalog.h"
#include "lib/rt/evcontract/evcontract.h"
#include "lib/rt/evdecl/evdecl.h"
#include "systems/factory_work/run/catalog/run_catalog.h"
#include "systems/factory_work/run/run_discard/run_discard.h"

__attribute__((warn_unused_result)) const run_discard_table *run_discard_read_table(const ev_view *view);
__attribute__((warn_unused_result)) unsigned char *run_discard_emit_run(ev_out *out, const run_wanted *event, uint32_t tail_bytes);
__attribute__((warn_unused_result)) bool run_discard_emit_done(ev_out *out, const run_discarded *event);

void run_discard_on_wanted(const ev_view *view, const ev_head *head, const run_discard_wanted *event, ev_out *out);
void run_discard_on_exited(const ev_view *view, const ev_head *head, const proc_exited *event, ev_out *out);
void run_discard_on_killed(const ev_view *view, const ev_head *head, const proc_killed *event, ev_out *out);
void run_discard_on_timed_out(const ev_view *view, const ev_head *head, const proc_timed_out *event, ev_out *out);
void run_discard_on_unknown(const ev_view *view, const ev_head *head, const proc_unknown *event, ev_out *out);
void run_discard_on_start_refused(const ev_view *view, const ev_head *head, const proc_start_refused *event, ev_out *out);
void run_discard_on_refused(const ev_view *view, const ev_head *head, const run_refused *event, ev_out *out);
void run_discard_on_lost(const ev_view *view, const ev_head *head, const run_lost *event, ev_out *out);

void run_discard_table_on_wanted(run_discard_table *table, const ev_head *head, const run_discard_wanted *event);
void run_discard_table_on_done(run_discard_table *table, const ev_head *head, const run_discarded *event);
void run_discard_table_on_exited(run_discard_table *table, const ev_head *head, const proc_exited *event);
void run_discard_table_on_killed(run_discard_table *table, const ev_head *head, const proc_killed *event);
void run_discard_table_on_timed_out(run_discard_table *table, const ev_head *head, const proc_timed_out *event);
void run_discard_table_on_unknown(run_discard_table *table, const ev_head *head, const proc_unknown *event);
void run_discard_table_on_start_refused(run_discard_table *table, const ev_head *head, const proc_start_refused *event);
void run_discard_table_on_refused(run_discard_table *table, const ev_head *head, const run_refused *event);
void run_discard_table_on_lost(run_discard_table *table, const ev_head *head, const run_lost *event);

#endif
