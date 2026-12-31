#include <stddef.h>

#include "lib/base/core/narrow.h"
#include "lib/mod/looks/src/looks_glue.h"
#include "lib/mod/looks/src/looks_inner.h"

static const int64_t day_us = 86400000000;

static uint32_t day_at(int64_t time_us) {
    int64_t day = time_us / day_us;
    if (day < 0) return 0;
    return core_at_most_u32((uint64_t)day, UINT32_MAX);
}

static bool is_free(const looks_person *row, uint32_t day) {
    return row->person == 0u || (row->day < day && day - row->day > 1u);
}

static looks_person turned_to(const looks_person *row, uint32_t day) {
    looks_person after = *row;
    if (row->day < day) after = (looks_person){.person = row->person, .day = day};
    if (row->day > day && row->day - day > 1u) after.day = day;
    return after;
}

const looks_person *looks_person_of(const looks_day *state, uint32_t person) {
    for (uint32_t index = 0; person != 0u && index < LOOKS_PEOPLE_MOST; index++) {
        if (state->rows[index].person == person) return &state->rows[index];
    }
    return NULL;
}

static uint32_t free_places(const looks_day *state, uint32_t day) {
    uint32_t found = 0;
    for (uint32_t index = 0; index < LOOKS_PEOPLE_MOST; index++) {
        if (is_free(&state->rows[index], day)) found++;
    }
    return found;
}

bool looks_room_for(const looks_day *state, uint32_t person, int64_t time_us) {
    const looks_person *row = looks_person_of(state, person);
    uint32_t day = 0;
    uint32_t opened = 0;
    if (time_us < 0) return false;
    day = day_at(time_us);
    if (row == NULL || is_free(row, day)) return state->waiting < free_places(state, day);
    opened = turned_to(row, day).opened;
    return opened < LOOKS_DAY_MOST && state->waiting < LOOKS_DAY_MOST - opened;
}

static bool is_better(const looks_person *row, const looks_person *spare, uint32_t day) {
    if (!is_free(row, day)) return false;
    return spare == NULL || (row->person == 0u && spare->person != 0u);
}

static looks_person *place_for(looks_day *state, uint32_t person, uint32_t day) {
    looks_person *spare = NULL;
    for (uint32_t index = 0; index < LOOKS_PEOPLE_MOST; index++) {
        looks_person *row = &state->rows[index];
        if (row->person == person) return row;
        if (is_better(row, spare, day)) spare = row;
    }
    return spare;
}

static void count_opened(looks_day *state, uint32_t person, uint32_t day) {
    looks_person *row = place_for(state, person, day);
    if (row == NULL) return;
    if (row->person != person) *row = (looks_person){.person = person, .day = day};
    *row = turned_to(row, day);
    if (row->opened < UINT32_MAX) row->opened++;
}

static void count_over(looks_day *state, uint32_t person, uint32_t day) {
    looks_person *row = place_for(state, person, day);
    looks_person after;
    if (row == NULL || row->person != person) return;
    after = turned_to(row, day);
    if (after.opened < LOOKS_DAY_MOST) return;
    if (after.over < UINT32_MAX) after.over++;
    *row = after;
}

void looks_day_on_asked(looks_day *state, const ev_head *head, const looks_asked *event) {
    (void)head;
    (void)event;
    if (state->waiting < UINT32_MAX) state->waiting++;
}

void looks_day_on_noted(looks_day *state, const ev_head *head, const looks_noted *event) {
    if (state->waiting > 0u) state->waiting--;
    if (event->person == 0u || head->time_us < 0) return;
    if (event->answer == LOOKS_OPENED) count_opened(state, event->person, day_at(head->time_us));
    if (event->answer == LOOKS_REFUSED) count_over(state, event->person, day_at(head->time_us));
}

void looks_day_on_step_refused(looks_day *state, const ev_head *head, const ev_step_refused *event) {
    (void)head;
    (void)event;
    state->waiting = 0;
}
