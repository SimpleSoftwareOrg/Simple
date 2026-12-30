#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#include "lib/mod/buslink/catalog/buslink_ways.h"

static bool row_names(const buslink_row *row, uint32_t list, uint16_t system) {
    return row->into != 0 && row->list == list && row->system == system;
}

static bool in_the_table(const buslink_ways *state, uint32_t list, uint16_t system) {
    for (uint32_t index = 0; index < BUSLINK_ROWS; index++) {
        if (row_names(&state->rows[index], list, system)) return true;
    }
    return false;
}

const buslink_row *buslink_row_of(const buslink_ways *state, const buslink_arrived *event) {
    for (uint32_t index = 0; index < BUSLINK_ROWS; index++) {
        const buslink_row *row = &state->rows[index];
        if (row_names(row, event->list, event->system) && row->kind == event->kind) return row;
    }
    return NULL;
}

static uint32_t place_of(const buslink_ways *state, uint32_t list, uint16_t system) {
    for (uint32_t index = 0; index < BUSLINK_WAYS; index++) {
        const buslink_way *way = &state->ways[index];
        if (way->used != 0 && way->list == list && way->system == system) return index;
    }
    return BUSLINK_WAYS;
}

const buslink_way *buslink_way_of(const buslink_ways *state, uint32_t list, uint16_t system) {
    uint32_t place = place_of(state, list, system);
    return place == BUSLINK_WAYS ? NULL : &state->ways[place];
}

uint64_t buslink_last(const buslink_ways *state, uint32_t list, uint16_t system) {
    const buslink_way *way = buslink_way_of(state, list, system);
    return way == NULL ? 0 : way->last;
}

static uint32_t free_place(const buslink_ways *state) {
    for (uint32_t index = 0; index < BUSLINK_WAYS; index++) {
        if (state->ways[index].used == 0) return index;
    }
    return BUSLINK_WAYS;
}

static uint32_t place_without_a_row(const buslink_ways *state) {
    for (uint32_t index = 0; index < BUSLINK_WAYS; index++) {
        if (!in_the_table(state, state->ways[index].list, state->ways[index].system)) return index;
    }
    return BUSLINK_WAYS;
}

static uint32_t new_place(const buslink_ways *state, const buslink_arrived *event) {
    uint32_t place = free_place(state);
    if (place == BUSLINK_WAYS && in_the_table(state, event->list, event->system)) return place_without_a_row(state);
    return place;
}

static bool length_fits(const buslink_row *row, uint32_t bytes) {
    uint32_t tail = bytes - row->fixed_bytes;
    if (bytes < row->fixed_bytes || tail > row->tail_bytes) return false;
    return row->record_bytes == 0 || tail % row->record_bytes == 0;
}

static buslink_answer judge_row(const buslink_ways *state, const buslink_arrived *event) {
    const buslink_row *row = buslink_row_of(state, event);
    if (row == NULL) return BUSLINK_NO_ROW;
    return length_fits(row, event->bytes) ? BUSLINK_GIVEN_ON : BUSLINK_WRONG_LENGTH;
}

buslink_answer buslink_judge(const buslink_ways *state, const buslink_arrived *event) {
    const buslink_way *way = buslink_way_of(state, event->list, event->system);
    uint64_t last = way == NULL ? 0 : way->last;
    if (event->seq <= last) return BUSLINK_OLD;
    if (way == NULL && new_place(state, event) == BUSLINK_WAYS) return BUSLINK_NO_PLACE;
    if (event->before != last) return BUSLINK_HOLE;
    return judge_row(state, event);
}

static void keep(buslink_ways *state, const buslink_arrived *event, buslink_way kept) {
    uint32_t place = place_of(state, event->list, event->system);
    if (place == BUSLINK_WAYS) place = new_place(state, event);
    kept.list = event->list;
    kept.system = event->system;
    kept.used = 1;
    if (place < BUSLINK_WAYS) state->ways[place] = kept;
}

void buslink_ways_on_arrived(buslink_ways *state, const ev_head *head, const buslink_arrived *event) {
    uint64_t last = buslink_last(state, event->list, event->system);
    (void)head;
    switch (buslink_judge(state, event)) {
    case BUSLINK_OLD:
    case BUSLINK_NO_PLACE: return;
    case BUSLINK_HOLE: keep(state, event, (buslink_way){.last = last, .hole_told = 1}); return;
    case BUSLINK_GIVEN_ON:
    case BUSLINK_NO_ROW:
    case BUSLINK_WRONG_LENGTH: keep(state, event, (buslink_way){.last = event->seq}); return;
    default: return;
    }
}
