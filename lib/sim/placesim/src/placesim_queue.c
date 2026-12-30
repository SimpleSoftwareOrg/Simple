#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#include "lib/sim/placesim/src/placesim_internal.h"

enum { CLAIM_GROWTH = 2 };

static uint32_t raised(uint32_t safe_kib, uint32_t allowed_kib, uint32_t largest_kib) {
    uint64_t least_kib = allowed_kib == 0 ? 1u : CLAIM_GROWTH * (uint64_t)allowed_kib;
    if (safe_kib == DEMAND_UNKNOWN || allowed_kib == DEMAND_UNKNOWN) return safe_kib;
    if (least_kib > largest_kib) least_kib = largest_kib;
    return safe_kib > least_kib ? safe_kib : least_kib & UINT32_MAX;
}

static bool fits_an_empty_machine(const placesim *sim, const placerule_job *job) {
    for (uint32_t index = 0; index < sim->plan->machine_count; index++) {
        placerule_machine empty = {.size = sim->plan->machines[index].size, .open = true};
        if (placerule_fits(&empty, job) == PLACERULE_FITS) return true;
    }
    return false;
}

static bool enter_claim(placesim *sim, uint32_t job, demand *expected, placerule_job *place) {
    if (placesim_sessions_is_session(sim, job)) return placesim_sessions_enter(sim, job, expected, place);
    return demand_claim_of(expected, &place->claim);
}

void placesim_enter(placesim *sim, uint32_t job) {
    placesim_state *state = &sim->jobs[job];
    const placesim_prognosis *prognosis = &sim->plan->prognosis;
    placesim_question question = {sim->now_ms, job, state->allowed_memory_kib, state->allowed_space_kib};
    demand expected = prognosis->expect(prognosis->context, &question);
    placerule_job *place = &sim->waiting[sim->waiting_count];
    state->expected_run_ms = expected.run_ms;
    expected.safe_memory_kib = raised(expected.safe_memory_kib, state->allowed_memory_kib, sim->largest_memory_kib);
    expected.safe_space_kib = raised(expected.safe_space_kib, state->allowed_space_kib, sim->largest_space_kib);
    *place = (placerule_job){.number = job, .processor_ms = expected.processor_ms};
    if (enter_claim(sim, job, &expected, place) && fits_an_empty_machine(sim, place)) {
        sim->waiting_count++;
        placesim_sessions_job_entered(sim, job);
        return;
    }
    sim->result.never_fits++;
    placesim_sessions_job_never_fits(sim, job);
}

static bool job_before(const placesim *sim, const placerule_job *left, const placerule_job *right) {
    bool left_urgent = placesim_sessions_is_urgent_build(sim, left->number);
    bool right_urgent = placesim_sessions_is_urgent_build(sim, right->number);
    if (left_urgent != right_urgent) return left_urgent;
    return sim->plan->rule.before(left, right);
}

static void sort_waiting(placesim *sim) {
    placerule_job *waiting = sim->waiting;
    for (uint32_t index = 0; index < sim->waiting_count; index++) {
        placerule_job job = waiting[index];
        uint64_t wait_ms = sim->now_ms - sim->plan->jobs[job.number].asked_ms;
        uint32_t place = index;
        job.wait_ms = placesim_smaller(wait_ms, PLACERULE_WAIT_MOST_MS) & UINT32_MAX;
        for (; place > 0 && job_before(sim, &job, &waiting[place - 1u]); place--) waiting[place] = waiting[place - 1u];
        waiting[place] = job;
    }
}

static bool fits_a_waiting_job(const placesim *sim, const placerule_machine *seen) {
    for (uint32_t index = 0; index < sim->waiting_count; index++) {
        if (placerule_fits(seen, &sim->waiting[index]) == PLACERULE_FITS) return true;
    }
    return false;
}

static placerule_answer choose(placesim *sim, const placerule_question *question) {
    const placesim_moving *moving = sim->plan->moving;
    placesim_choice choice = {.place = *question, .missing_bytes = sim->missing_bytes, .link_bytes_per_s = sim->link_bytes_per_s};
    uint32_t job = question->job.number;
    uint32_t set;
    if (moving == NULL || moving->place == NULL) return sim->plan->rule.place(question);
    set = moving->inputs[job].set;
    choice.input_bytes = set == 0 ? 0 : (uint64_t)moving->set_kib[set - 1u] * PLACESIM_KIB;
    choice.run_ms = sim->jobs[job].expected_run_ms;
    for (uint32_t index = 0; index < question->count; index++) {
        sim->missing_bytes[index] = placesim_files_missing(sim, index, job);
        sim->link_bytes_per_s[index] = placesim_free_link(sim, index);
    }
    return moving->place(&choice);
}

static bool first_wait_now(placesim *sim, uint32_t job) {
    bool first = !sim->jobs[job].wait_noted;
    sim->jobs[job].wait_noted = true;
    return first;
}

typedef struct place_turn {
    placerule_question question;
    placerule_reason held_for;
    bool held;
    bool again;
} place_turn;

static void note_wait(placesim *sim, uint32_t job, placerule_reason reason) {
    if (!first_wait_now(sim, job)) return;
    if (sim->jobs[job].account_waits || !placesim_account_has_room(sim, job, sim->fastest_milli)) {
        placesim_sessions_note_full(sim, PLACESIM_DIM_ACCOUNT);
    } else {
        placesim_sessions_note_reason(sim, reason);
    }
}

static bool try_place_one(placesim *sim, placerule_question *question, placerule_reason *reason) {
    uint32_t job = question->job.number;
    placerule_answer answer;
    *reason = PLACERULE_FITS;
    if (!placesim_sessions_parent_ready(sim, job)) return false;
    answer = choose(sim, question);
    *reason = answer.reason;
    sim->jobs[job].account_waits = false;
    if (answer.machine < question->count) {
        if (placesim_account_has_room(sim, job, sim->plan->machines[answer.machine].speed_milli)) {
            placesim_begin(sim, answer.machine, &question->job);
            return true;
        }
        sim->jobs[job].account_waits = true;
    }
    note_wait(sim, job, *reason);
    return false;
}

static void hold_back(placesim *sim, uint32_t job, placerule_reason held_for) {
    sim->jobs[job].account_waits = false;
    if (first_wait_now(sim, job)) placesim_sessions_note_reason(sim, held_for);
}

static bool still_waits(placesim *sim, place_turn *turn, const placerule_job *job) {
    bool session = placesim_sessions_is_session(sim, job->number);
    placerule_reason reason = PLACERULE_FITS;
    if (session && turn->held) hold_back(sim, job->number, turn->held_for);
    if (session && (turn->held || turn->again)) return true;
    turn->question.job = *job;
    if (try_place_one(sim, &turn->question, &reason)) {
        if (session && sim->jobs[job->number].builds_active > 0) turn->again = true;
        return false;
    }
    if (placesim_sessions_is_urgent_build(sim, job->number)) {
        turn->held = true;
        turn->held_for = reason;
    }
    return true;
}

static bool place_pass(placesim *sim) {
    place_turn turn = {.question = {.machines = sim->seen, .count = sim->plan->machine_count}};
    uint32_t left = 0;
    sort_waiting(sim);
    for (uint32_t index = 0; index < sim->waiting_count; index++) {
        placerule_job job = sim->waiting[index];
        if (!still_waits(sim, &turn, &job)) continue;
        sim->waiting[left] = job;
        left++;
    }
    sim->waiting_count = left;
    return turn.again;
}

void placesim_place(placesim *sim) {
    sim->accounts_counted = false;
    for (uint32_t index = 0; index < sim->waiting_count; index++) {
        sim->jobs[sim->waiting[index].number].wait_noted = false;
        sim->jobs[sim->waiting[index].number].account_waits = false;
    }
    while (place_pass(sim)) {}
    placesim_accounts_count(sim);
    for (uint32_t index = 0; index < sim->plan->machine_count; index++) {
        sim->hosts[index].idle_while_fitting = sim->seen[index].running == 0 && fits_a_waiting_job(sim, &sim->seen[index]);
    }
}
