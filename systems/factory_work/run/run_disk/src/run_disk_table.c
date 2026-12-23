#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>
#include <string.h>

#include "systems/factory_work/run/run_disk/src/run_disk_glue.h"

static bool watch_is_on(const run_disk_state *state) {
    return state != NULL && state->look.watch == RUN_DISK_WATCH_ON;
}

clockwake_need run_disk_need(const run_disk_state *state) {
    clockwake_need need = {.seconds = 0u, .data_time = false};
    if (!watch_is_on(state) || state->look.step_run != 0u) return need;
    if (state->look.fresh_left != 0u || state->look.left_s == 0u) need.seconds = 1u;
    else need.seconds = state->look.left_s;
    return need;
}

bool run_disk_active_step(const run_disk_state *state, uint64_t step_id) {
    uint64_t base;
    if (state == NULL || state->look.step_run == 0u) return false;
    if (!steps_is(step_id, STEPS_DISK, STEPS_DISK)) return false;
    base = steps_run(step_id);
    return base != 0u && base == state->look.step_run;
}

bool run_disk_exited_good(const proc_exited *event) {
    if (event == NULL) return false;
    return event->term_kind == PROC_TERM_EXITED && event->exit_code == 0;
}

bool run_disk_root_active(const disk_book_root *root) {
    return root != NULL && root->path_bytes > 0u && root->state != RUN_DISK_STATE_GONE;
}

bool run_disk_found_differs(const disk_book_row *row, const diskline *line) {
    if (row == NULL || line == NULL) return false;
    if (row->root != line->root || row->hidden != line->hidden) return true;
    if (row->name_bytes != line->name_len) return true;
    if (line->name_len == 0u) return false;
    return memcmp(row->name, line->name, line->name_len) != 0;
}

void run_disk_rest(run_disk_look *look, uint32_t left_s) {
    uint8_t is_on = look->watch == RUN_DISK_WATCH_ON ? 1u : 0u;
    look->left_s = is_on == 1u ? left_s : 0u;
    look->fresh_left = is_on;
}

bool run_disk_learns(const run_disk_look *look) {
    if (look->learned >= RUN_DISK_LEARN_MOST) return false;
    return look->last_read_us == 0 || look->found >= RUN_DISK_FOUND_MOST;
}

uint32_t run_disk_fail_wait(uint8_t failures) {
    static const uint32_t waits[RUN_DISK_FAIL_CAP] = {
        RUN_DISK_FAIL_1_S, RUN_DISK_FAIL_2_S, RUN_DISK_FAIL_3_S,
        RUN_DISK_FAIL_4_S, RUN_DISK_FAIL_5_S, RUN_DISK_FAIL_MAX_S};
    if (failures <= 1u) return waits[0];
    if (failures >= RUN_DISK_FAIL_CAP) return waits[RUN_DISK_FAIL_CAP - 1u];
    return waits[failures - 1u];
}

static uint32_t rest_after(const run_disk_look *look, bool good) {
    if (!good) return run_disk_fail_wait(look->failures);
    return look->learned != 0u ? 0u : RUN_DISK_REST_S;
}

void run_disk_end_look(run_disk_state *state, uint64_t step_id, bool good) {
    if (!run_disk_active_step(state, step_id)) return;
    state->look.step_run = 0u;
    if (good) state->look.failures = 0u;
    else if (state->look.failures < RUN_DISK_FAIL_CAP) state->look.failures++;
    run_disk_rest(&state->look, rest_after(&state->look, good));
}
