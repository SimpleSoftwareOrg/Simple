#include "tools/lake/sessionplay/sessionplay.h"

#include <stdbool.h>
#include <stdint.h>
#include <string.h>

#include "lib/sim/simrng/simrng.h"
#include "tools/lake/sessionplay/src/sessionplay_wave.h"

enum { PERCENT = 100, HOUR_MS = 3600000 };

static const uint32_t sessionplay_levels[SESSIONPLAY_LEVELS] = {5, 10, 20, 30, 40, 50};

static demand expect_truth(void *context, const placesim_question *question) {
    const placesim_job *jobs = context;
    demand expected = jobs[question->job].truth;
    expected.safe_memory_kib = expected.memory_kib == DEMAND_UNKNOWN ? 1u : expected.memory_kib;
    expected.safe_space_kib = expected.space_kib == DEMAND_UNKNOWN ? 1u : expected.space_kib;
    return expected;
}

static void ignore_end(void *context, const placesim_end *end) {
    (void)context;
    (void)end;
}

typedef struct level_spec {
    const sessionplay_input *input;
    uint32_t level;
    uint32_t waves;
} level_spec;

static uint32_t waves_most(const sessionplay_profiles *profiles, uint32_t level) {
    uint32_t largest = 1;
    for (uint32_t index = 0; index < profiles->count; index++) {
        uint32_t jobs = 1u + profiles->rows[index].build_count;
        if (jobs > largest) largest = jobs;
    }
    return SESSIONPLAY_LEVEL_JOBS / (level * largest);
}

static bool play(sessionplay_work *work, const sessionplay_input *input, uint32_t job_count) {
    placesim_rc status;
    work->sessions = (placesim_sessions){work->accounts, input->profiles->count, work->sorted_meta};
    work->plan = (placesim_plan){.machines = work->machines,
                                 .jobs = work->sorted_jobs,
                                 .machine_count = input->machines->count,
                                 .job_count = job_count,
                                 .rule = {placerule_before, placerule_least_loaded},
                                 .prognosis = {work->sorted_jobs, expect_truth, ignore_end},
                                 .sessions = &work->sessions};
    status = placesim_run(&work->sim, &work->plan, &work->result);
    work->sim_steps += work->sim.steps;
    return status == PLACESIM_OK;
}

static bool play_alone(sessionplay_work *work, const level_spec *spec) {
    for (uint32_t lane = 0; lane < spec->level; lane++) {
        uint32_t first = work->lane_first[lane];
        uint32_t count = work->lane_first[lane + 1u] - first;
        sessionplay_wave_arrange(work, first, count);
        work->sorted_meta[work->inverse[first]].account = PLACESIM_SESSION_NO_ACCOUNT;
        if (!play(work, spec->input, count)) return false;
        work->lane_alone_ms[lane] = work->sim.session_loads.session_total_ms;
    }
    return true;
}

typedef struct level_totals {
    sessionplay_row *row;
    uint64_t ended;
    uint64_t session_ms;
    uint64_t alone_ms;
    uint64_t span_ms;
    uint64_t first_full_ms;
} level_totals;

static void note_first_full(const placesim_session_loads *loads, level_totals *totals) {
    sessionplay_row *row = totals->row;
    if (loads->first_full == PLACESIM_DIM_NONE || loads->first_full_ms > totals->first_full_ms) return;
    if (loads->first_full_ms == totals->first_full_ms && loads->first_full > row->first_full) return;
    row->first_full = loads->first_full;
    totals->first_full_ms = loads->first_full_ms;
}

static void fold_wave(const sessionplay_work *work, level_totals *totals) {
    sessionplay_row *row = totals->row;
    for (uint32_t lane = 0; lane < row->sessions; lane++) {
        const placesim_state *state = &work->sim.jobs[work->inverse[work->lane_first[lane]]];
        if (!state->ended) continue;
        totals->ended++;
        if (work->lane_alone_ms[lane] == 0) {
            row->uncompared++;
            continue;
        }
        totals->session_ms += state->answer_ms;
        totals->alone_ms += work->lane_alone_ms[lane];
    }
    row->waves++;
    row->stopped += work->result.stopped;
    row->not_ended += work->job_count - work->result.ended;
    note_first_full(&work->sim.session_loads, totals);
}

static void finish_level_row(const level_totals *totals) {
    sessionplay_row *row = totals->row;
    uint64_t more_ms = totals->session_ms > totals->alone_ms ? totals->session_ms - totals->alone_ms : 0;
    if (totals->span_ms > 0) row->per_hour = totals->ended * HOUR_MS / totals->span_ms;
    if (totals->ended == row->uncompared) return;
    row->alone_ms = totals->alone_ms / (totals->ended - row->uncompared);
    row->slower_percent = (more_ms * PERCENT + totals->alone_ms - 1u) / totals->alone_ms;
}

static bool play_wave(sessionplay_work *work, const level_spec *spec, level_totals *totals) {
    if (!play_alone(work, spec)) return false;
    sessionplay_wave_arrange(work, 0, work->job_count);
    if (!play(work, spec->input, work->job_count)) return false;
    fold_wave(work, totals);
    for (uint32_t index = 0; index < spec->input->profiles->count; index++) work->accounts[index].room = work->sim.accounts[index].view;
    return true;
}

static bool play_day(sessionplay_work *work, const level_spec *spec, uint32_t seed, level_totals *totals) {
    simrng_t rng;
    sessionplay_wave next = {spec->input->profiles, spec->level, 0, &rng};
    simrng_seed(&rng, seed * 1000003u + spec->level);
    sessionplay_wave_reset(work, spec->input);
    for (uint32_t wave = 0; wave < spec->waves && next.base_ms < SESSIONPLAY_DAY_MS; wave++) {
        sessionplay_wave_build(work, &next);
        if (!play_wave(work, spec, totals)) return false;
        next.base_ms = work->sim.now_ms;
        if (work->sim.session_loads.session_stuck + work->sim.waiting_count > 0) break;
    }
    totals->span_ms += next.base_ms;
    return true;
}

static sessionplay_rc run_level(sessionplay_work *work, const level_spec *spec, sessionplay_row *row) {
    level_totals totals = {.row = row, .first_full_ms = UINT64_MAX};
    row->sessions = spec->level;
    for (uint32_t seed = 1; seed <= spec->input->seeds; seed++) {
        if (!play_day(work, spec, seed, &totals)) return SESSIONPLAY_E_LIMIT;
    }
    finish_level_row(&totals);
    return SESSIONPLAY_OK;
}

static bool input_valid(const sessionplay_input *input) {
    if (input->machines->count == 0 || input->profiles->count == 0) return false;
    return input->seeds > 0 && input->seeds <= SESSIONPLAY_MAX_SEEDS;
}

static bool row_fits_bar(const sessionplay_row *row) {
    if (row->slower_percent > SESSIONPLAY_SLOWER_MAX_PERCENT || row->uncompared != 0) return false;
    return row->stopped == 0 && row->not_ended == 0;
}

sessionplay_rc sessionplay_run(sessionplay_work *work, const sessionplay_input *input, sessionplay_summary *summary) {
    memset(summary, 0, sizeof *summary);
    work->sim_steps = 0;
    if (!input_valid(input)) return SESSIONPLAY_E_LIMIT;
    summary->machine_count = input->machines->count;
    summary->account_count = input->profiles->count;
    summary->seeds = input->seeds;
    for (uint32_t index = 0; index < SESSIONPLAY_LEVELS; index++) {
        uint32_t level = sessionplay_levels[index];
        level_spec spec = {input, level, waves_most(input->profiles, level)};
        sessionplay_rc status = run_level(work, &spec, &summary->rows[index]);
        if (status != SESSIONPLAY_OK) return status;
        if (row_fits_bar(&summary->rows[index])) summary->up_to = level;
    }
    return SESSIONPLAY_OK;
}
