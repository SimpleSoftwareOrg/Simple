#ifndef SYSTEMS_FACTORY_WORK_RUN_RUN_DISK_SRC_RUN_DISK_GLUE_H
#define SYSTEMS_FACTORY_WORK_RUN_RUN_DISK_SRC_RUN_DISK_GLUE_H

#include <stdbool.h>
#include <stdint.h>

#include "lib/fmt/diskline/diskline.h"
#include "lib/mod/clock/catalog/clock_catalog.h"
#include "lib/mod/clock/catalog/clockwake.h"
#include "lib/mod/proc/catalog/proc_catalog.h"
#include "lib/rt/evcontract/evcontract.h"
#include "lib/rt/evdecl/evdecl.h"
#include "systems/factory_work/run/catalog/run_catalog.h"
#include "systems/factory_work/run/disk_book/disk_book.h"
#include "systems/factory_work/run/disk_look/disk_look.h"
#include "systems/factory_work/run/disk_rules/disk_rules.h"
#include "systems/factory_work/run/run_disk/run_disk.h"
#include "systems/factory_work/run/run_ledger/run_ledger.h"
#include "systems/factory_work/run/steps/steps.h"

enum {
    RUN_DISK_ROOT_WORK = 0,
    RUN_DISK_ROOT_RUNS = 1,
    RUN_DISK_ROOT_CACHES = 2,
    RUN_DISK_STEP_WALL_MS = 3900000,
    RUN_DISK_STREAMS = 3,
    RUN_DISK_LINES_MOST = DISK_BOOK_ROOTS,
    RUN_DISK_FREE_MOST = RUN_DISK_LINES_MOST + DISK_BOOK_ROOTS,
    RUN_DISK_ANSWERS_MOST = DISK_LOOK_ITEMS,
    RUN_DISK_FOUND_MOST = 32,
    RUN_DISK_LEARN_MOST = 8,
    RUN_DISK_REST_S = 60,
    RUN_DISK_SIZE_MOST = RUN_DISK_ANSWERS_MOST + RUN_DISK_FOUND_MOST,
    RUN_DISK_SAME_MOST = 1,
    RUN_DISK_FAIL_1_S = 60,
    RUN_DISK_FAIL_2_S = 120,
    RUN_DISK_FAIL_3_S = 240,
    RUN_DISK_FAIL_4_S = 480,
    RUN_DISK_FAIL_5_S = 960,
    RUN_DISK_FAIL_MAX_S = 1800,
    RUN_DISK_FAIL_CAP = 6
};

typedef struct run_disk_scratch {
    run_disk_state state;
    const run_ledger_book *ledger;
    disk_book_due_item due_room[DISK_LOOK_ITEMS];
    uint64_t same[RUN_DISK_SAME_MAX];
    char list_text[DISK_LOOK_TEXT_MAX];
    diskline line;
    uint32_t same_count;
    uint32_t free_sent;
    uint32_t answers;
    uint32_t found_sent;
} run_disk_scratch;

__attribute__((warn_unused_result)) const run_disk_state *run_disk_read_state(const ev_view *view);
__attribute__((warn_unused_result)) const run_ledger_book *run_disk_read_ledger(const ev_view *view);
__attribute__((warn_unused_result)) run_disk_scratch *run_disk_begin(const ev_view *view, ev_out *out);
__attribute__((warn_unused_result)) unsigned char *run_disk_emit_wanted(ev_out *out, const run_wanted *event, uint32_t tail_bytes);
__attribute__((warn_unused_result)) unsigned char *run_disk_emit_free(ev_out *out, const run_disk_free *event, uint32_t tail_bytes);
__attribute__((warn_unused_result)) unsigned char *run_disk_emit_size(ev_out *out, const run_disk_size *event, uint32_t tail_bytes);
__attribute__((warn_unused_result)) unsigned char *run_disk_emit_same(ev_out *out, const run_disk_same *event, uint32_t tail_bytes);

__attribute__((warn_unused_result)) bool run_disk_send_ask(ev_out *out, run_disk_scratch *scratch, const ev_head *head);
__attribute__((warn_unused_result)) clockwake_need run_disk_need_view(const ev_view *view, int64_t time_us);

__attribute__((warn_unused_result)) bool run_disk_active_step(const run_disk_state *state, uint64_t step_id);
__attribute__((warn_unused_result)) bool run_disk_exited_good(const proc_exited *event);
__attribute__((warn_unused_result)) bool run_disk_root_active(const disk_book_root *root);
__attribute__((warn_unused_result)) bool run_disk_found_differs(const disk_book_row *row, const diskline *line);
void run_disk_rest(run_disk_look *look, uint32_t left_s);
__attribute__((warn_unused_result)) bool run_disk_learns(const run_disk_look *look);
__attribute__((warn_unused_result)) uint32_t run_disk_fail_wait(uint8_t failures);
void run_disk_end_look(run_disk_state *state, uint64_t step_id, bool good);
void run_disk_send_free(ev_out *out, run_disk_scratch *scratch, const ev_head *head, const run_disk_free *record);
void run_disk_send_size(ev_out *out, run_disk_scratch *scratch, const ev_head *head, const run_disk_size *record);
void run_disk_send_same(ev_out *out, run_disk_scratch *scratch, const ev_head *head);
void run_disk_label(const run_disk_scratch *scratch, const disk_book_row *row, int64_t now_us, run_disk_size *record);
void run_disk_take_line(ev_out *out, run_disk_scratch *scratch, const ev_head *head);

void run_disk_on_watch(const ev_view *view, const ev_head *head, const run_disk_watch *event, ev_out *out);
void run_disk_on_tick(const ev_view *view, const ev_head *head, const clock_tick *event, ev_out *out);
void run_disk_on_stored(const ev_view *view, const ev_head *head, const proc_output_stored *event, ev_out *out);
void run_disk_on_exited(const ev_view *view, const ev_head *head, const proc_exited *event, ev_out *out);
void run_disk_on_killed(const ev_view *view, const ev_head *head, const proc_killed *event, ev_out *out);
void run_disk_on_timed_out(const ev_view *view, const ev_head *head, const proc_timed_out *event, ev_out *out);
void run_disk_on_unknown(const ev_view *view, const ev_head *head, const proc_unknown *event, ev_out *out);
void run_disk_on_start_refused(const ev_view *view, const ev_head *head, const proc_start_refused *event, ev_out *out);
void run_disk_on_refused(const ev_view *view, const ev_head *head, const run_refused *event, ev_out *out);
void run_disk_on_lost(const ev_view *view, const ev_head *head, const run_lost *event, ev_out *out);
void run_disk_on_boot(const ev_view *view, const ev_head *head, const ev_started *event, ev_out *out);

void run_disk_state_on_watch(run_disk_state *state, const ev_head *head, const run_disk_watch *event);
void run_disk_state_on_wanted(run_disk_state *state, const ev_head *head, const run_wanted *event);
void run_disk_state_on_free(run_disk_state *state, const ev_head *head, const run_disk_free *event, ev_bytes tail);
void run_disk_state_on_size(run_disk_state *state, const ev_head *head, const run_disk_size *event, ev_bytes tail);
void run_disk_state_on_same(run_disk_state *state, const ev_head *head, const run_disk_same *event, ev_bytes tail);
void run_disk_state_on_exited(run_disk_state *state, const ev_head *head, const proc_exited *event);
void run_disk_state_on_killed(run_disk_state *state, const ev_head *head, const proc_killed *event);
void run_disk_state_on_timed_out(run_disk_state *state, const ev_head *head, const proc_timed_out *event);
void run_disk_state_on_unknown(run_disk_state *state, const ev_head *head, const proc_unknown *event);
void run_disk_state_on_start_refused(run_disk_state *state, const ev_head *head, const proc_start_refused *event);
void run_disk_state_on_refused(run_disk_state *state, const ev_head *head, const run_refused *event);
void run_disk_state_on_lost(run_disk_state *state, const ev_head *head, const run_lost *event);
void run_disk_state_on_tick(run_disk_state *state, const ev_head *head, const clock_tick *event);
void run_disk_state_on_wake(run_disk_state *state, const ev_head *head, const clock_wake *event);
void run_disk_state_on_boot(run_disk_state *state, const ev_head *head, const ev_started *event);

#endif
