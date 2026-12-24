#include <stdint.h>
#include <string.h>

#include "lib/mod/stepguard/src/stepguard_glue.h"

static uint32_t left_after(uint32_t left_s, uint32_t passed_s) {
    return left_s > passed_s ? left_s - passed_s : 0;
}

static void slots_age(stepguard_slot *slots, uint32_t passed_s) {
    for (uint32_t index = 0; index < STEPGUARD_SLOTS; index++) {
        slots[index].left_s = left_after(slots[index].left_s, passed_s);
        if (slots[index].left_s == 0) memset(&slots[index], 0, sizeof slots[index]);
    }
}

static void slots_take(stepguard_slot *slots, const stepguard_slot *fresh) {
    if (slots[0].left_s > STEPGUARD_WINDOW_S - STEPGUARD_SLOT_S) {
        stepguard_slot_add(&slots[0], fresh);
        return;
    }
    memmove(&slots[1], &slots[0], (STEPGUARD_SLOTS - 1) * sizeof slots[0]);
    slots[0] = *fresh;
    slots[0].left_s = STEPGUARD_WINDOW_S;
}

static void end_episode(stepguard_counts *state) {
    state->told = 0;
    state->episode = 0;
}

void stepguard_counts_on_tick(stepguard_counts *state, const ev_head *head, const clock_tick *event) {
    uint32_t passed_s = stepguard_sum(event->missed, 1);
    (void)head;
    state->wake_s = 0;
    slots_age(state->slots, passed_s);
    state->calm_s = left_after(state->calm_s, passed_s);
    if (state->fresh.count != 0) {
        slots_take(state->slots, &state->fresh);
        memset(&state->fresh, 0, sizeof state->fresh);
        state->calm_s = STEPGUARD_WINDOW_S;
    }
    if (state->calm_s == 0 && state->told == 0) end_episode(state);
}

void stepguard_counts_on_started(stepguard_counts *state, const ev_head *head, const ev_started *event) {
    (void)head;
    (void)event;
    state->wake_s = 0;
}

void stepguard_counts_on_step_refused(stepguard_counts *state, const ev_head *head, const ev_step_refused *event) {
    if (head->cause == 0) return;
    if (state->fresh.count == 0) state->fresh.first_us = head->time_us;
    state->fresh.count = stepguard_sum(state->fresh.count, 1);
    state->episode = stepguard_sum(state->episode, 1);
    state->last_us = head->time_us;
    stepguard_row_note(state, event);
}

void stepguard_counts_on_many(stepguard_counts *state, const ev_head *head, const stepguard_many *event) {
    (void)head;
    (void)event;
    state->told = 1;
}

void stepguard_counts_on_quiet(stepguard_counts *state, const ev_head *head, const stepguard_quiet *event) {
    (void)head;
    (void)event;
    end_episode(state);
}

void stepguard_counts_on_wake(stepguard_counts *state, const ev_head *head, const clock_wake *event) {
    (void)head;
    state->wake_s = clockwake_fold(state->wake_s, event);
}
