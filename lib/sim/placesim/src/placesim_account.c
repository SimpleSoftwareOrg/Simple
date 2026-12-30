#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>
#include <string.h>

#include "lib/sim/placesim/src/placesim_internal.h"

enum { ACCOUNT_LOOKS = 64 };

static int64_t advance_us(int64_t base_us, uint64_t delta_us) {
    uint64_t half = (uint64_t)INT64_MAX;
    while (delta_us > half) {
        base_us += INT64_MAX;
        delta_us -= half;
    }
    return base_us + (int64_t)delta_us;
}

static uint64_t window_start_us(const accountroom_window *window, uint64_t started_us) {
    uint64_t reset_u = window->reset_us > 0 ? (uint64_t)window->reset_us : 0;
    uint64_t win_start = reset_u > window->length_us ? reset_u - window->length_us : 0;
    return started_us > win_start ? started_us : win_start;
}

static uint64_t capped_add(uint64_t left, uint64_t right) {
    return right > PLACESIM_LATEST_MS - left ? PLACESIM_LATEST_MS : left + right;
}

static uint64_t run_at(uint32_t run_ms, uint32_t speed_milli) {
    uint64_t known_ms = run_ms == 0 ? 1u : run_ms;
    return (known_ms * PLACESIM_WHOLE + speed_milli - 1u) / speed_milli;
}

static uint64_t own_ms(const placesim *sim, const placesim_state *state) {
    const placesim_host *host = &sim->hosts[state->machine];
    uint64_t left = state->left;
    uint64_t rate = host->rate;
    if (state->phase == PLACESIM_RUNS && state->rate != 0) {
        rate = state->rate;
        left -= placesim_smaller(left, rate * (sim->now_ms - host->counted_ms));
    }
    return left == 0 || rate == 0 ? 0 : (left - 1u) / rate + 1u;
}

static uint64_t remaining_ms(const placesim *sim, uint32_t job) {
    const placesim_state *state = &sim->jobs[job];
    return capped_add(placesim_files_ms(sim, state->machine, job), placesim_smaller(own_ms(sim, state), PLACESIM_LATEST_MS));
}

static bool end_is_known(const placesim_state *state) {
    bool build_to_come = state->phase == PLACESIM_WAITS_FOR_BUILD && state->builds_active == 0;
    return state->builds_waiting_ms == 0 && !build_to_come;
}

static uint64_t expected_end_us(const placesim *sim, uint32_t job) {
    const placesim_state *state = &sim->jobs[job];
    uint64_t forecast_ms = state->started_ms + run_at(state->expected_run_ms, sim->plan->machines[state->machine].speed_milli);
    uint64_t work_ms = capped_add(capped_add(sim->now_ms, remaining_ms(sim, job)), state->builds_ms);
    if (!end_is_known(state)) return PLACESIM_LATEST_MS * PLACESIM_WHOLE;
    return (forecast_ms > work_ms ? forecast_ms : work_ms) * PLACESIM_WHOLE;
}

static void keep_longest(uint64_t *longest_ms, uint64_t build_ms) {
    if (build_ms > *longest_ms) *longest_ms = build_ms;
}

static void count_placed_build(placesim *sim, uint32_t job) {
    uint32_t parent = sim->plan->sessions->jobs[job].parent_job;
    if (parent != PLACESIM_SESSION_NO_PARENT) keep_longest(&sim->jobs[parent].builds_ms, remaining_ms(sim, job));
}

static void count_waiting_build(placesim *sim, uint32_t job) {
    uint32_t parent = sim->plan->sessions->jobs[job].parent_job;
    if (parent == PLACESIM_SESSION_NO_PARENT) return;
    keep_longest(&sim->jobs[parent].builds_waiting_ms, run_at(sim->jobs[job].expected_run_ms, sim->fastest_milli));
}

static void forget_builds(placesim_state *state) {
    state->builds_ms = 0;
    state->builds_waiting_ms = 0;
}

static void count_builds(placesim *sim) {
    for (uint32_t machine = 0; machine < sim->plan->machine_count; machine++) {
        for (uint32_t job = sim->hosts[machine].first; job != PLACESIM_NO_JOB; job = sim->jobs[job].next) forget_builds(&sim->jobs[job]);
    }
    for (uint32_t index = 0; index < sim->waiting_count; index++) forget_builds(&sim->jobs[sim->waiting[index].number]);
    for (uint32_t machine = 0; machine < sim->plan->machine_count; machine++) {
        for (uint32_t job = sim->hosts[machine].first; job != PLACESIM_NO_JOB; job = sim->jobs[job].next) count_placed_build(sim, job);
    }
    for (uint32_t index = 0; index < sim->waiting_count; index++) {
        uint32_t job = sim->waiting[index].number;
        if (sim->jobs[job].machine == PLACESIM_NO_JOB) count_waiting_build(sim, job);
    }
}

static uint32_t share_for_ms(uint64_t hour_ppm, uint64_t run_ms) {
    uint64_t effective = hour_ppm != 0 ? hour_ppm : 1u;
    uint64_t hours = run_ms / PLACESIM_HOUR_MS;
    uint64_t rest = run_ms % PLACESIM_HOUR_MS;
    uint64_t used;
    if (hours != 0 && effective > ACCOUNTROOM_WHOLE_PPM / hours) return ACCOUNTROOM_WHOLE_PPM;
    used = hours * effective + (rest * effective + PLACESIM_HOUR_MS - 1u) / PLACESIM_HOUR_MS;
    return used > ACCOUNTROOM_WHOLE_PPM ? ACCOUNTROOM_WHOLE_PPM : used & UINT32_MAX;
}

static uint64_t span_ms(uint64_t from_us, uint64_t until_us) {
    return until_us > from_us ? (until_us - from_us + PLACESIM_WHOLE - 1u) / PLACESIM_WHOLE : 0;
}

static bool uses_account(const placesim *sim, uint32_t job) {
    const placesim_session_job *meta = &sim->plan->sessions->jobs[job];
    return meta->account != PLACESIM_SESSION_NO_ACCOUNT && meta->parent_job == PLACESIM_SESSION_NO_PARENT;
}

static void reserve_job(placesim *sim, uint32_t job) {
    const placesim_session_job *meta = &sim->plan->sessions->jobs[job];
    uint64_t end_us = expected_end_us(sim, job);
    placesim_account_state *acct = &sim->accounts[meta->account];
    for (uint32_t win = 0; win < acct->view.window_count; win++) {
        const accountroom_window *window = &acct->view.window[win];
        uint64_t reset_us = window->reset_us > 0 ? (uint64_t)window->reset_us : 0;
        uint64_t start_us = window_start_us(window, sim->jobs[job].started_ms * PLACESIM_WHOLE);
        uint64_t next_end_us = placesim_smaller(end_us, reset_us + window->length_us);
        uint64_t hour_ppm = window->hour_ppm[meta->kind];
        acct->reserved_ppm[win] += share_for_ms(hour_ppm, span_ms(start_us, placesim_smaller(end_us, reset_us)));
        acct->reserved_next_ppm[win] += share_for_ms(hour_ppm, span_ms(reset_us, next_end_us));
        if (!end_is_known(&sim->jobs[job])) acct->reserved_later_ppm[win] += share_for_ms(hour_ppm, span_ms(0, window->length_us));
    }
}

static void sync_window(accountroom_window *window, int64_t now_us) {
    if (!window->left_known) return;
    if (window->length_us > 0 && window->reset_us <= now_us) {
        uint64_t whole = placesim_passed_us(window->reset_us, now_us) / window->length_us;
        if (whole < placesim_passed_us(window->reset_us, INT64_MAX) / window->length_us) {
            window->reset_us = advance_us(window->reset_us, (whole + 1u) * window->length_us);
            window->left_ppm = window->fresh_ppm;
        }
    }
    if (window->reset_us > now_us && window->sampled_us <= now_us) {
        if (placesim_passed_us(now_us, window->reset_us) <= window->length_us) window->sampled_us = now_us;
    }
}

static void sync_account(placesim *sim, uint32_t index) {
    accountroom_account *view = &sim->accounts[index].view;
    int64_t now_us = (int64_t)(sim->now_ms * PLACESIM_WHOLE);
    for (uint32_t win = 0; win < view->window_count; win++) sync_window(&view->window[win], now_us);
}

void placesim_accounts_count(placesim *sim) {
    if (sim->plan->sessions == NULL || sim->plan->sessions->account_count == 0 || sim->accounts_counted) return;
    sim->accounts_counted = true;
    for (uint32_t index = 0; index < sim->plan->sessions->account_count; index++) {
        placesim_account_state *acct = &sim->accounts[index];
        sync_account(sim, index);
        memset(acct->reserved_ppm, 0, sizeof acct->reserved_ppm);
        memset(acct->reserved_next_ppm, 0, sizeof acct->reserved_next_ppm);
        memset(acct->reserved_later_ppm, 0, sizeof acct->reserved_later_ppm);
    }
    count_builds(sim);
    for (uint32_t machine = 0; machine < sim->plan->machine_count; machine++) {
        for (uint32_t job = sim->hosts[machine].first; job != PLACESIM_NO_JOB; job = sim->jobs[job].next) {
            if (uses_account(sim, job)) reserve_job(sim, job);
        }
    }
}

static uint64_t resets_between(const accountroom_window *earlier, const accountroom_window *later) {
    return earlier->length_us == 0 ? 0 : placesim_passed_us(earlier->reset_us, later->reset_us) / earlier->length_us;
}

static void look_ahead(placesim_account_state *acct, uint64_t at_ms) {
    acct->check = acct->view;
    for (uint32_t win = 0; win < acct->check.window_count; win++) {
        accountroom_window *window = &acct->check.window[win];
        uint64_t taken[] = {acct->reserved_ppm[win], acct->reserved_next_ppm[win], acct->reserved_later_ppm[win]};
        const uint64_t last = sizeof taken / sizeof taken[0] - 1u;
        uint64_t resets;
        sync_window(window, (int64_t)(at_ms * PLACESIM_WHOLE));
        resets = resets_between(&acct->view.window[win], window);
        window->left_ppm = placesim_less_ppm(window->left_ppm, taken[placesim_smaller(resets, last)]);
        window->fresh_ppm = placesim_less_ppm(window->fresh_ppm, taken[placesim_smaller(resets + 1u, last)]);
    }
}

static uint64_t placed_builds_ms(const placesim *sim, uint32_t job, uint64_t at_ms) {
    uint64_t left_ms = sim->jobs[job].builds_ms;
    return left_ms - placesim_smaller(left_ms, at_ms - sim->now_ms);
}

static accountroom_question question_at(const placesim *sim, uint32_t job, uint64_t at_ms) {
    const placesim_state *state = &sim->jobs[job];
    const placesim_session_job *meta = &sim->plan->sessions->jobs[job];
    uint64_t builds_ms = placed_builds_ms(sim, job, at_ms);
    if (state->builds_waiting_ms > builds_ms) builds_ms = state->builds_waiting_ms;
    return (accountroom_question){.now_us = (int64_t)(at_ms * PLACESIM_WHOLE),
                                  .fresh_us = sim->plan->sessions->accounts[meta->account].fresh_us,
                                  .run_us = placesim_smaller((run_at(state->expected_run_ms, state->account_speed_milli) + builds_ms) *
                                                                 PLACESIM_WHOLE,
                                                             ACCOUNTROOM_LENGTH_MOST_US),
                                  .kind = meta->kind,
                                  .needs_agent = true};
}

bool placesim_account_has_room(placesim *sim, uint32_t job, uint32_t speed_milli) {
    accountroom_question question;
    placesim_account_state *acct;
    if (sim->plan->sessions == NULL) return true;
    if (!uses_account(sim, job)) return true;
    placesim_accounts_count(sim);
    sim->jobs[job].account_speed_milli = speed_milli;
    acct = &sim->accounts[sim->plan->sessions->jobs[job].account];
    look_ahead(acct, sim->now_ms);
    question = question_at(sim, job, sim->now_ms);
    return accountroom_of(&acct->check, &question).verdict == ACCOUNTROOM_ROOM;
}

void placesim_account_charge(placesim *sim, uint32_t job) {
    const placesim_session_job *meta = &sim->plan->sessions->jobs[job];
    uint64_t now_us = sim->now_ms * PLACESIM_WHOLE;
    accountroom_account *view;
    if (!uses_account(sim, job)) return;
    sync_account(sim, meta->account);
    view = &sim->accounts[meta->account].view;
    for (uint32_t win = 0; win < view->window_count; win++) {
        accountroom_window *window = &view->window[win];
        uint64_t used_ms = span_ms(window_start_us(window, sim->jobs[job].started_ms * PLACESIM_WHOLE), now_us);
        if (!window->left_known || window->reset_us <= (int64_t)now_us) continue;
        window->left_ppm = placesim_less_ppm(window->left_ppm, share_for_ms(window->hour_ppm[meta->kind], used_ms));
    }
}

static uint64_t next_room_ms(placesim *sim, uint32_t job, uint64_t until_ms) {
    placesim_account_state *acct = &sim->accounts[sim->plan->sessions->jobs[job].account];
    uint64_t at_ms = sim->now_ms + 1u;
    for (uint32_t look = 0; look < ACCOUNT_LOOKS && at_ms < until_ms; look++) {
        accountroom_question question = question_at(sim, job, at_ms);
        bool run_shrinks = placed_builds_ms(sim, job, at_ms) > sim->jobs[job].builds_waiting_ms;
        uint64_t wait_ms;
        look_ahead(acct, at_ms);
        if (accountroom_of(&acct->check, &question).verdict == ACCOUNTROOM_ROOM) return at_ms;
        wait_ms = placesim_account_wait_ms(acct, &question, run_shrinks);
        if (wait_ms == 0) return PLACESIM_NEVER;
        at_ms += wait_ms;
    }
    return PLACESIM_NEVER;
}

uint64_t placesim_accounts_next_ms(placesim *sim, uint64_t until_ms) {
    uint64_t next = placesim_smaller(until_ms, PLACESIM_LATEST_MS + 1u);
    if (sim->plan->sessions == NULL || sim->plan->sessions->account_count == 0) return PLACESIM_NEVER;
    for (uint32_t index = 0; index < sim->waiting_count; index++) {
        uint32_t job = sim->waiting[index].number;
        if (!sim->jobs[job].account_waits) continue;
        next = placesim_smaller(next, next_room_ms(sim, job, next));
    }
    return next <= PLACESIM_LATEST_MS ? next : PLACESIM_NEVER;
}
