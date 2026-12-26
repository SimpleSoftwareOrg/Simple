#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#include "lib/sim/placesim/src/placesim_internal.h"

static uint32_t raised(uint32_t safe_kib, uint32_t allowed_kib, uint32_t largest_kib) {
    uint64_t least_kib = allowed_kib == 0 ? 1u : 2u * (uint64_t)allowed_kib;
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
    if (demand_claim_of(&expected, &place->claim) && fits_an_empty_machine(sim, place)) sim->waiting_count++;
    else sim->result.never_fits++;
}

static void sort_waiting(placesim *sim) {
    placerule_job *waiting = sim->waiting;
    for (uint32_t index = 0; index < sim->waiting_count; index++) {
        placerule_job job = waiting[index];
        uint64_t wait_ms = sim->now_ms - sim->plan->jobs[job.number].asked_ms;
        uint32_t place = index;
        job.wait_ms = placesim_smaller(wait_ms, PLACERULE_WAIT_MOST_MS) & UINT32_MAX;
        for (; place > 0 && sim->plan->rule.before(&job, &waiting[place - 1u]); place--) waiting[place] = waiting[place - 1u];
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

void placesim_place(placesim *sim) {
    placerule_question question = {.machines = sim->seen, .count = sim->plan->machine_count};
    uint32_t left = 0;
    sort_waiting(sim);
    for (uint32_t index = 0; index < sim->waiting_count; index++) {
        placerule_answer answer;
        question.job = sim->waiting[index];
        answer = choose(sim, &question);
        if (answer.machine < question.count) {
            placesim_begin(sim, answer.machine, &question.job);
            continue;
        }
        sim->waiting[left] = question.job;
        left++;
    }
    sim->waiting_count = left;
    for (uint32_t index = 0; index < question.count; index++) {
        sim->hosts[index].idle_while_fitting = sim->seen[index].running == 0 && fits_a_waiting_job(sim, &sim->seen[index]);
    }
}
