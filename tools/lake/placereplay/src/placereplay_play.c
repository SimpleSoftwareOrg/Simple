#include <stdbool.h>
#include <stdint.h>
#include <string.h>

#include "tools/lake/placereplay/src/placereplay_internal.h"

enum { PERCENT = 100, NEW_MOST_PERCENT = 95 };

_Static_assert(sizeof(placesim_result) == PLACEREPLAY_PUSHED_OUT * sizeof(uint64_t), "a result is twelve figures");

static const placereplay *replayed;

static bool came_earlier(const placerule_job *left, const placerule_job *right) {
    return left->number < right->number;
}

static placerule_job with_source(const placerule_job *job) {
    placerule_job told = *job;
    told.guessed = replayed->answers[job->number].guessed;
    return told;
}

static bool goes_first(const placerule_job *left, const placerule_job *right) {
    placerule_job one = with_source(left);
    placerule_job other = with_source(right);
    return placerule_before(&one, &other);
}

static placerule_answer first_that_fits(const placerule_question *question) {
    placerule_answer answer = {PLACERULE_NO_MACHINE, PLACERULE_NOT_OPEN};
    for (uint32_t index = 0; index < question->count; index++) {
        answer.reason = placerule_fits(&question->machines[index], &question->job);
        if (answer.reason != PLACERULE_FITS) continue;
        answer.machine = index;
        return answer;
    }
    return answer;
}

placereplay_rc placereplay_run(placereplay *work, placereplay_guess guess, placereplay_rule rule, placereplay_total *total) {
    static const placesim_rule rules[PLACEREPLAY_RULES] = {{came_earlier, first_that_fits}, {goes_first, placerule_least_loaded}};
    placesim_plan plan = {.machines = work->machines,
                          .jobs = work->jobs,
                          .machine_count = work->input->machines->count,
                          .job_count = work->count,
                          .rule = rules[rule],
                          .prognosis = {work, placereplay_expect, placereplay_ended}};
    placesim_result result;
    replayed = work;
    work->guess = guess;
    work->ends = 0;
    work->pushed_out = 0;
    work->written = true;
    memset(work->rows, 0, sizeof work->rows);
    if (placesim_run(&work->sim, &plan, &result) != PLACESIM_OK) return PLACEREPLAY_E_LIMIT;
    memcpy(total->figures, &result, sizeof result);
    total->figures[PLACEREPLAY_PUSHED_OUT] = work->pushed_out;
    return work->written ? PLACEREPLAY_OK : PLACEREPLAY_E_WRITE;
}

placereplay_goal placereplay_goal_of(const placereplay_total *old, const placereplay_total *new_rule) {
    uint64_t old_ms = old->figures[PLACEREPLAY_MEAN];
    uint64_t new_ms = new_rule->figures[PLACEREPLAY_MEAN];
    placereplay_goal goal = {.more_stopped = (int64_t)new_rule->figures[PLACEREPLAY_STOPPED] - (int64_t)old->figures[PLACEREPLAY_STOPPED]};
    if (old_ms == 0) return goal;
    goal.faster_percent = ((int64_t)old_ms - (int64_t)new_ms) * PERCENT / (int64_t)old_ms;
    goal.reached = new_ms * PERCENT <= old_ms * NEW_MOST_PERCENT && goal.more_stopped <= 0;
    return goal;
}

static placereplay_rc run_pair(placereplay *work, placereplay_guess guess, const placereplay_out *decisions) {
    placereplay_total totals[PLACEREPLAY_RULES];
    for (placereplay_rule rule = PLACEREPLAY_FIRST_FIT; rule < PLACEREPLAY_RULES; rule++) {
        placereplay_rc result;
        work->decisions = guess == PLACEREPLAY_STATISTICS && rule == PLACEREPLAY_LEAST_LOADED ? decisions : NULL;
        result = placereplay_run(work, guess, rule, &totals[rule]);
        if (result != PLACEREPLAY_OK) return result;
        for (uint32_t index = 0; index < PLACEREPLAY_RESULTS; index++) work->totals[guess][rule].figures[index] += totals[rule].figures[index];
    }
    if (totals[PLACEREPLAY_LEAST_LOADED].figures[PLACEREPLAY_MEAN] > totals[PLACEREPLAY_FIRST_FIT].figures[PLACEREPLAY_MEAN]) work->slower[guess]++;
    return PLACEREPLAY_OK;
}

placereplay_rc placereplay_play(placereplay *work, const placereplay_input *input, const placereplay_out *table,
                                const placereplay_out *decisions) {
    memset(work->totals, 0, sizeof work->totals);
    memset(work->slower, 0, sizeof work->slower);
    work->decisions = decisions;
    if (decisions != NULL && !placereplay_write_decision_head(work)) return PLACEREPLAY_E_WRITE;
    for (uint32_t seed = 1; seed <= input->seeds; seed++) {
        if (!placereplay_lay(work, input, seed)) return PLACEREPLAY_E_LIMIT;
        for (placereplay_guess guess = PLACEREPLAY_FIXED; guess < PLACEREPLAY_GUESSES; guess++) {
            placereplay_rc result = run_pair(work, guess, decisions);
            if (result != PLACEREPLAY_OK) return result;
        }
    }
    return placereplay_write_table(work, table) ? PLACEREPLAY_OK : PLACEREPLAY_E_WRITE;
}
