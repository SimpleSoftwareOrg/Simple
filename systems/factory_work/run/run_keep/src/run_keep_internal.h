#ifndef SYSTEMS_FACTORY_WORK_RUN_RUN_KEEP_SRC_RUN_KEEP_INTERNAL_H
#define SYSTEMS_FACTORY_WORK_RUN_RUN_KEEP_SRC_RUN_KEEP_INTERNAL_H

#include <stdbool.h>
#include <stdint.h>

#include "lib/mod/clock/catalog/clock_catalog.h"
#include "lib/mod/clock/catalog/clockwake.h"
#include "lib/mod/proc/catalog/proc_catalog.h"
#include "lib/rt/evcontract/evcontract.h"
#include "lib/rt/evdecl/evdecl.h"
#include "systems/factory_work/run/catalog/run_catalog.h"
#include "systems/factory_work/run/run_keep/run_keep.h"

enum { RUN_KEEP_NAME_ROOM = PROC_PROGRAM_BYTES_MAX + 1 };

typedef struct run_keep_tail {
    char name[RUN_KEEP_NAME_ROOM];
    char folder[RUN_KEEP_NAME_ROOM];
    uint32_t name_bytes;
    uint32_t folder_bytes;
    uint32_t rest_bytes;
    bool marked;
    const unsigned char *rest;
} run_keep_tail;

typedef struct run_after {
    run_table table;
    ev_head head;
    bool begun;
    uint8_t reserved[7];
} run_after;

_Static_assert(sizeof(run_after) == RUN_KEEP_SCRATCH_BYTES, "the copy of the table fills the scratch");

__attribute__((warn_unused_result)) bool run_keep_live(uint8_t state);
__attribute__((warn_unused_result)) bool run_keep_reusable(const run_slot *slot);
__attribute__((warn_unused_result)) bool run_keep_has_room(const run_table *table);
__attribute__((warn_unused_result)) run_slot *run_keep_slot(run_table *table, uint64_t run_id);
__attribute__((warn_unused_result)) const run_slot *run_keep_next_unreported(const run_table *table);
__attribute__((warn_unused_result)) uint32_t run_keep_left_after(uint32_t left_s, const clock_tick *tick);
__attribute__((warn_unused_result)) uint32_t run_keep_deadline_s(uint32_t wall_limit_ms);

void run_keep_table_on_start(run_table *table, const ev_head *head, const proc_start_wanted *event);
void run_keep_table_on_project(run_table *table, const ev_head *head, const run_project_set *event);
void run_keep_table_on_refused(run_table *table, const ev_head *head, const run_refused *event);
void run_keep_table_on_lost(run_table *table, const ev_head *head, const run_lost *event);
void run_keep_table_on_kill(run_table *table, const ev_head *head, const proc_kill_wanted *event);
void run_keep_table_on_started(run_table *table, const ev_head *head, const proc_started *event);
void run_keep_table_on_output(run_table *table, const ev_head *head, const proc_output_stored *event);
void run_keep_table_on_exited(run_table *table, const ev_head *head, const proc_exited *event);
void run_keep_table_on_killed(run_table *table, const ev_head *head, const proc_killed *event);
void run_keep_table_on_timed_out(run_table *table, const ev_head *head, const proc_timed_out *event);
void run_keep_table_on_unknown(run_table *table, const ev_head *head, const proc_unknown *event);
void run_keep_table_on_start_refused(run_table *table, const ev_head *head, const proc_start_refused *event);
void run_keep_table_on_tick(run_table *table, const ev_head *head, const clock_tick *event);
void run_keep_table_on_wake(run_table *table, const ev_head *head, const clock_wake *event);
void run_keep_table_on_boot(run_table *table, const ev_head *head, const ev_started *event);

__attribute__((warn_unused_result)) const run_table *run_keep_read_table(const ev_view *view);
__attribute__((warn_unused_result)) unsigned char *run_keep_emit_start(ev_out *out, const proc_start_wanted *event, uint32_t tail_bytes);
__attribute__((warn_unused_result)) bool run_keep_emit_refused(ev_out *out, const run_refused *event);
__attribute__((warn_unused_result)) bool run_keep_emit_lost(ev_out *out, const run_lost *event);
__attribute__((warn_unused_result)) bool run_keep_emit_kill(ev_out *out, const proc_kill_wanted *event);
__attribute__((warn_unused_result)) run_after *run_keep_begin(const ev_view *view, const ev_head *head, ev_out *out);
__attribute__((warn_unused_result)) run_after *run_keep_after_of(ev_out *out);
__attribute__((warn_unused_result)) bool run_keep_tail_of(const run_table *table, const run_wanted *event, ev_bytes tail, run_keep_tail *into);
__attribute__((warn_unused_result)) bool run_keep_send_start(ev_out *out, const proc_start_wanted *start, const run_keep_tail *tail);
__attribute__((warn_unused_result)) bool run_keep_send_refused(ev_out *out, const run_refused *event);
__attribute__((warn_unused_result)) bool run_keep_send_lost(ev_out *out, const run_lost *event);
__attribute__((warn_unused_result)) bool run_keep_send_kill(ev_out *out, const proc_kill_wanted *event);

void run_keep_on_wanted(const ev_view *view, const ev_head *head, const run_wanted *event, ev_out *out);
void run_keep_on_tick(const ev_view *view, const ev_head *head, const clock_tick *event, ev_out *out);
void run_keep_on_boot(const ev_view *view, const ev_head *head, const ev_started *event, ev_out *out);

#endif
