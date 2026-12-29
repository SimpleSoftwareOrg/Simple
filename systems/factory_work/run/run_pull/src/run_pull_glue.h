#ifndef SYSTEMS_FACTORY_WORK_RUN_RUN_PULL_SRC_RUN_PULL_GLUE_H
#define SYSTEMS_FACTORY_WORK_RUN_RUN_PULL_SRC_RUN_PULL_GLUE_H

#include <stdbool.h>
#include <stdint.h>

#include "lib/mod/clock/catalog/clock_catalog.h"
#include "lib/mod/clock/catalog/clockwake.h"
#include "lib/mod/proc/catalog/proc_catalog.h"
#include "lib/rt/evcontract/evcontract.h"
#include "lib/rt/evdecl/evdecl.h"
#include "systems/factory_work/run/catalog/run_catalog.h"
#include "systems/factory_work/run/run_pull/run_pull.h"
#include "systems/factory_work/run/steps/steps.h"

enum {
    RUN_PULL_STEP_WALL_MS = 120000,
    RUN_PULL_STREAMS = 3,
    RUN_PULL_TAIL_MAX = 128,
    RUN_PULL_FIRST_S = 30,
    RUN_PULL_PENDING_S = 60,
    RUN_PULL_MISS2_S = 120,
    RUN_PULL_MISS3_S = 240,
    RUN_PULL_SETTLED_S = 300,
    RUN_PULL_MISSES_MAX = 9,
    RUN_PULL_UNSURE_MAX = 5
};

__attribute__((warn_unused_result)) const run_pull_table *run_pull_read_table(const ev_view *view);
__attribute__((warn_unused_result)) unsigned char *run_pull_emit_wanted(ev_out *out, const run_wanted *event, uint32_t tail_bytes);
__attribute__((warn_unused_result)) bool run_pull_emit_seen(ev_out *out, const run_pull_seen *event);
__attribute__((warn_unused_result)) bool run_pull_emit_merge(ev_out *out, const run_pull_merge *event);

__attribute__((warn_unused_result)) run_pull_table *run_pull_begin(const ev_view *view, ev_out *out);
__attribute__((warn_unused_result)) bool run_pull_send_ask(ev_out *out, const run_pull_slot *slot, uint64_t tick_seq);
__attribute__((warn_unused_result)) clockwake_need run_pull_need_view(const ev_view *view, int64_t time_us);

__attribute__((warn_unused_result)) uint32_t run_pull_index(const run_pull_table *table, uint64_t run_id);
__attribute__((warn_unused_result)) run_pull_slot *run_pull_step_slot(run_pull_table *table, uint64_t step_id);
__attribute__((warn_unused_result)) const run_pull_slot *run_pull_step_find(const run_pull_table *table, uint64_t step_id);
__attribute__((warn_unused_result)) run_pull_slot *run_pull_due(run_pull_table *table);
__attribute__((warn_unused_result)) run_pull_slot *run_pull_claim(run_pull_table *table, const run_published *event);
void run_pull_wait(run_pull_slot *slot, uint32_t left_s);
__attribute__((warn_unused_result)) bool run_pull_exited_good(const proc_exited *event);
void run_pull_table_on_end(run_pull_table *table, uint64_t step_id, bool good);

void run_pull_on_published(const ev_view *view, const ev_head *head, const run_published *event, ev_out *out);
void run_pull_on_tick(const ev_view *view, const ev_head *head, const clock_tick *event, ev_out *out);
void run_pull_on_stored(const ev_view *view, const ev_head *head, const proc_output_stored *event, ev_out *out);
void run_pull_on_exited(const ev_view *view, const ev_head *head, const proc_exited *event, ev_out *out);
void run_pull_on_killed(const ev_view *view, const ev_head *head, const proc_killed *event, ev_out *out);
void run_pull_on_timed_out(const ev_view *view, const ev_head *head, const proc_timed_out *event, ev_out *out);
void run_pull_on_unknown(const ev_view *view, const ev_head *head, const proc_unknown *event, ev_out *out);
void run_pull_on_start_refused(const ev_view *view, const ev_head *head, const proc_start_refused *event, ev_out *out);
void run_pull_on_refused(const ev_view *view, const ev_head *head, const run_refused *event, ev_out *out);
void run_pull_on_lost(const ev_view *view, const ev_head *head, const run_lost *event, ev_out *out);
void run_pull_on_boot(const ev_view *view, const ev_head *head, const ev_started *event, ev_out *out);

void run_pull_table_on_published(run_pull_table *table, const ev_head *head, const run_published *event);
void run_pull_table_on_wanted(run_pull_table *table, const ev_head *head, const run_wanted *event);
void run_pull_table_on_seen(run_pull_table *table, const ev_head *head, const run_pull_seen *event);
void run_pull_table_on_merge(run_pull_table *table, const ev_head *head, const run_pull_merge *event);
void run_pull_table_on_exited(run_pull_table *table, const ev_head *head, const proc_exited *event);
void run_pull_table_on_killed(run_pull_table *table, const ev_head *head, const proc_killed *event);
void run_pull_table_on_timed_out(run_pull_table *table, const ev_head *head, const proc_timed_out *event);
void run_pull_table_on_unknown(run_pull_table *table, const ev_head *head, const proc_unknown *event);
void run_pull_table_on_start_refused(run_pull_table *table, const ev_head *head, const proc_start_refused *event);
void run_pull_table_on_refused(run_pull_table *table, const ev_head *head, const run_refused *event);
void run_pull_table_on_lost(run_pull_table *table, const ev_head *head, const run_lost *event);
void run_pull_table_on_tick(run_pull_table *table, const ev_head *head, const clock_tick *event);
void run_pull_table_on_wake(run_pull_table *table, const ev_head *head, const clock_wake *event);
void run_pull_table_on_boot(run_pull_table *table, const ev_head *head, const ev_started *event);

#endif
