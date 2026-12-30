#include "tools/lake/sessionplay/src/sessionplay_wave.h"

#include <stdbool.h>
#include <stdint.h>
#include <string.h>

enum { STAGGER_CAP_MS = 60000 };

static const uint64_t SESSIONPLAY_US_PER_S = 1000000u;

static void open_account(placesim_account *account, const sessionplay_profile *row) {
    accountroom_window *window = &account->room.window[0];
    memset(account, 0, sizeof *account);
    account->fresh_us = (uint64_t)row->window_s * SESSIONPLAY_US_PER_S;
    account->room.window_count = 1;
    window->length_us = account->fresh_us;
    window->reset_us = (int64_t)account->fresh_us;
    window->left_ppm = row->left_ppm;
    window->fresh_ppm = row->fresh_ppm;
    window->hour_ppm[row->kind] = row->hour_ppm;
    window->hour_known[row->kind] = true;
    window->left_known = true;
}

void sessionplay_wave_reset(sessionplay_work *work, const sessionplay_input *input) {
    for (uint32_t index = 0; index < input->machines->count; index++) work->machines[index] = input->machines->rows[index].machine;
    for (uint32_t index = 0; index < input->profiles->count; index++) open_account(&work->accounts[index], &input->profiles->rows[index]);
}

static uint32_t cpu_ms_of(uint32_t run_ms, uint32_t cpu_milli) {
    return ((uint64_t)run_ms * cpu_milli / 1000u) & UINT32_MAX;
}

static uint32_t add_job(sessionplay_work *work, placesim_job job, placesim_session_job meta) {
    uint32_t index = work->job_count;
    work->jobs[index] = job;
    work->meta[index] = meta;
    work->job_count++;
    return index;
}

typedef struct session_spawn {
    const sessionplay_profile *row;
    uint32_t account_index;
    uint64_t asked_ms;
    simrng_t *rng;
} session_spawn;

static void add_builds(sessionplay_work *work, const session_spawn *spawn, uint32_t parent_index) {
    const sessionplay_profile *row = spawn->row;
    for (uint32_t build = 0; build < row->build_count; build++) {
        uint64_t offset = simrng_below(spawn->rng, row->rest_ms);
        placesim_job bjob = {.asked_ms = spawn->asked_ms + offset,
                             .truth = {.run_ms = row->build_ms,
                                       .processor_ms = cpu_ms_of(row->build_ms, row->build_cpu_milli),
                                       .memory_kib = row->build_memory_kib,
                                       .space_kib = row->build_space_kib}};
        placesim_session_job bmeta = {.parent_job = parent_index, .account = PLACESIM_SESSION_NO_ACCOUNT, .kind = row->kind};
        (void)add_job(work, bjob, bmeta);
    }
}

static placesim_session_job make_session_meta(const session_spawn *spawn) {
    const sessionplay_profile *row = spawn->row;
    uint32_t start_offset = row->peak_count > 0 ? simrng_below(spawn->rng, row->rest_ms) & UINT32_MAX : 0;
    uint32_t period = row->peak_count > 1 ? row->rest_ms / row->peak_count : 0;
    return (placesim_session_job){.parent_job = PLACESIM_SESSION_NO_PARENT,
                                  .account = spawn->account_index,
                                  .kind = row->kind,
                                  .safe_peak_kib = row->safe_peak_kib,
                                  .peak_kib = row->peak_kib,
                                  .peak_count = row->peak_count,
                                  .peak_start_ms = start_offset,
                                  .peak_duration_ms = row->peak_ms,
                                  .peak_period_ms = period,
                                  .is_session = true};
}

static void add_session_with_builds(sessionplay_work *work, const session_spawn *spawn) {
    const sessionplay_profile *row = spawn->row;
    placesim_job session_job = {.asked_ms = spawn->asked_ms,
                                .truth = {.run_ms = row->rest_ms,
                                          .processor_ms = cpu_ms_of(row->rest_ms, row->rest_cpu_milli),
                                          .memory_kib = row->rest_memory_kib,
                                          .space_kib = row->rest_space_kib}};
    add_builds(work, spawn, add_job(work, session_job, make_session_meta(spawn)));
}

static bool job_comes_before(const sessionplay_work *work, uint32_t left, uint32_t right) {
    uint64_t left_ms = work->jobs[left].asked_ms;
    uint64_t right_ms = work->jobs[right].asked_ms;
    if (left_ms != right_ms) return left_ms < right_ms;
    if (work->meta[left].is_session != work->meta[right].is_session) return work->meta[left].is_session;
    return left < right;
}

static void apply_order(sessionplay_work *work, uint32_t count) {
    for (uint32_t index = 0; index < count; index++) work->inverse[work->order[index]] = index;
    for (uint32_t index = 0; index < count; index++) {
        uint32_t from = work->order[index];
        work->sorted_jobs[index] = work->jobs[from];
        work->sorted_meta[index] = work->meta[from];
        if (work->sorted_meta[index].parent_job != PLACESIM_SESSION_NO_PARENT) {
            work->sorted_meta[index].parent_job = work->inverse[work->sorted_meta[index].parent_job];
        }
    }
}

void sessionplay_wave_arrange(sessionplay_work *work, uint32_t first, uint32_t count) {
    for (uint32_t index = 0; index < count; index++) work->order[index] = first + index;
    for (uint32_t gap = count; gap > 1;) {
        gap = (gap * 5u + 6u) / 11u;
        for (uint32_t index = gap; index < count; index++) {
            uint32_t value = work->order[index];
            uint32_t place = index;
            for (; place >= gap && job_comes_before(work, value, work->order[place - gap]); place -= gap) {
                work->order[place] = work->order[place - gap];
            }
            work->order[place] = value;
        }
    }
    apply_order(work, count);
}

void sessionplay_wave_build(sessionplay_work *work, const sessionplay_wave *wave) {
    const sessionplay_profiles *profiles = wave->profiles;
    work->job_count = 0;
    for (uint32_t lane = 0; lane < wave->level; lane++) {
        uint32_t account = lane % profiles->count;
        const sessionplay_profile *row = &profiles->rows[account];
        uint32_t stagger = row->rest_ms / 4u > STAGGER_CAP_MS ? STAGGER_CAP_MS : row->rest_ms / 4u;
        uint64_t offset = stagger > 0 ? simrng_below(wave->rng, stagger) : 0;
        session_spawn spawn = {row, account, wave->base_ms + offset, wave->rng};
        work->lane_first[lane] = work->job_count;
        add_session_with_builds(work, &spawn);
    }
    work->lane_first[wave->level] = work->job_count;
}
