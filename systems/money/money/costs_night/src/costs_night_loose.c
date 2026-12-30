#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#include "systems/money/money/costs_night/src/costs_night_part.h"

enum { COSTS_NIGHT_POS_WORDS = 4, COSTS_NIGHT_WORD_BITS = 64 };

typedef struct loose_state {
    const costs_night_input *input;
    costs_night_scratch *scratch;
    costs_night *out;
    uint64_t unlisted[COSTS_NIGHT_POS_WORDS];
    costs_night_cursor resume_cursor;
    uint32_t resume_event;
} loose_state;

static costs_night_loose *loose_at(costs_night *out, uint8_t position) {
    for (uint32_t index = 0; index < out->n_loose; index++)
        if (out->loose[index].position == position) return &out->loose[index];
    if (out->n_loose >= COSTS_NIGHT_LOOSE_CAP) return NULL;
    out->loose[out->n_loose].position = position;
    return &out->loose[out->n_loose++];
}

static bool stood_in_prefix(const costs_night_scratch *scratch, uint32_t upto, const costs_shift *shift) {
    for (uint32_t index = 0; index < upto; index++)
        if (scratch->shifts[index].position == shift->position && scratch->shifts[index].person == shift->person) return true;
    return false;
}

static bool stood_in_alone(const costs_night_scratch *scratch, uint32_t upto, const costs_shift *shift) {
    for (uint32_t index = 0; index < upto; index++)
        if (scratch->alone[index].position == shift->position && scratch->alone[index].person == shift->person) return true;
    return false;
}

static bool event_has_pair(const money_venue_venue *venue, const money_venue_shifts_event *event, const costs_shift *shift) {
    money_venue_shifts_walk walk;
    money_venue_shifts_shift seen;
    money_venue_shifts_open(venue, event, &walk);
    while (money_venue_shifts_next(&walk, &seen)) {
        if (seen.person == shift->person && seen.position == shift->position) return true;
    }
    return false;
}

static bool stood_in_later_events(const loose_state *state, uint32_t event_no, const costs_shift *shift) {
    costs_night_cursor cursor = state->resume_cursor;
    costs_night_event prev;
    uint32_t prev_no = state->resume_event;
    while (prev_no < event_no && costs_night_next_event(state->input->venue, state->input->day, &cursor, &prev)) {
        if (prev.cancelled || !costs_night_wants(state->input, prev.held.identity)) continue;
        if (event_has_pair(state->input->venue, &prev.held, shift)) return true;
        prev_no++;
    }
    return false;
}

static bool is_loose_shift(const costs_night_input *input, const costs_shift *shift) {
    if (shift->person == 0) return false;
    if (costs_person_salaried(input->book, shift->person, input->day)) return false;
    return costs_position_owner(input->book, shift->position, input->day) == 0;
}

static void add_pay_to(int64_t *target, int64_t cents, costs_night *out) {
    int64_t sum = 0;
    if (__builtin_add_overflow(*target, cents, &sum)) out->reasons |= COSTS_NIGHT_LEFT_OVERFLOW;
    else *target = sum;
}

static void add_loose_pay(costs_night *out, costs_night_loose *loose, const costs_shift *shift) {
    if (shift->has_pay) {
        add_pay_to(&out->loose_pay_cents, shift->pay_cents, out);
        if (loose != NULL) add_pay_to(&loose->pay_cents, shift->pay_cents, out);
        return;
    }
    out->loose_unpaid = true;
    if (loose != NULL) loose->unpaid = true;
}

static void note_unlisted(loose_state *state, uint8_t position) {
    uint32_t word = position / COSTS_NIGHT_WORD_BITS;
    uint64_t bit = (uint64_t)1 << (position % COSTS_NIGHT_WORD_BITS);
    state->out->reasons |= COSTS_NIGHT_LEFT_LIMIT | COSTS_NIGHT_LEFT_LOOSE_SHIFT;
    if ((state->unlisted[word] & bit) != 0) return;
    state->unlisted[word] |= bit;
    state->out->n_loose_unlisted++;
}

static void record_loose(loose_state *state, const costs_shift *shift, bool seen_before) {
    costs_night_loose *loose = loose_at(state->out, shift->position);
    if (loose == NULL) {
        note_unlisted(state, shift->position);
        add_loose_pay(state->out, NULL, shift);
        return;
    }
    if (!seen_before) loose->persons++;
    add_loose_pay(state->out, loose, shift);
}

static void take_event_loose(loose_state *state, uint32_t event_no, uint32_t live_index, uint32_t staffed) {
    for (uint32_t index = 0; index < staffed; index++) {
        const costs_shift *shift = &state->scratch->alone[index];
        bool seen;
        if (!is_loose_shift(state->input, shift)) continue;
        if (live_index + index < state->scratch->n_live_shifts) {
            seen = stood_in_prefix(state->scratch, live_index + index, shift);
        } else {
            seen = stood_in_prefix(state->scratch, state->scratch->n_live_shifts, shift) ||
                   stood_in_alone(state->scratch, index, shift) ||
                   stood_in_later_events(state, event_no, shift);
        }
        record_loose(state, shift, seen);
    }
}

static void take_loose_all(loose_state *state) {
    costs_night_cursor cursor = {.step = 0};
    uint32_t event_no = 0;
    uint32_t live_index = 0;
    while (costs_night_next_event(state->input->venue, state->input->day, &cursor, &state->scratch->met)) {
        uint32_t staffed;
        if (state->scratch->met.cancelled || !costs_night_wants(state->input, state->scratch->met.held.identity)) continue;
        staffed = costs_night_shifts_alone(state->input, state->scratch);
        take_event_loose(state, event_no, live_index, staffed);
        live_index += staffed;
        event_no++;
        if (live_index <= state->scratch->n_live_shifts) {
            state->resume_cursor = cursor;
            state->resume_event = event_no;
        }
    }
}

void costs_night_take_loose(const costs_night_input *input, costs_night_scratch *scratch, costs_night *out) {
    loose_state state = {.input = input, .scratch = scratch, .out = out};
    if (scratch->over) {
        take_loose_all(&state);
        return;
    }
    for (uint32_t index = 0; index < scratch->n_live_shifts; index++) {
        const costs_shift *shift = &scratch->shifts[index];
        if (!is_loose_shift(input, shift)) continue;
        record_loose(&state, shift, stood_in_prefix(scratch, index, shift));
    }
}
