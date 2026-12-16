#include <stdbool.h>
#include <stdint.h>
#include <string.h>

#include "lib/fmt/eutime/eutime.h"
#include "systems/house/cases/cases_export/src/cases_export_glue.h"
#include "systems/house/cases/cases_words/cases_words.h"

enum { MICROS = 1000000 };

int64_t cases_export_until(int64_t asked_us) {
    int64_t from_s = asked_us / MICROS + CASES_EXPORT_KEEP_S;
    int64_t midnight = eutime_local_to_utc(eutime_local_day(from_s, CASES_WORDS_UTC_OFFSET_S) + 1, 0, CASES_WORDS_UTC_OFFSET_S);
    int64_t noon = eutime_night_start_utc(eutime_night(from_s, CASES_WORDS_UTC_OFFSET_S) + 1, CASES_WORDS_UTC_OFFSET_S);
    return (midnight < noon ? midnight : noon) * MICROS;
}

const cases_export_row *cases_export_of_case(const cases_export_book *book, uint32_t case_id) {
    for (uint32_t index = 0; index < CASES_EXPORT_ROWS; index++) {
        const cases_export_row *row = &book->rows[index];
        if (row->phase != CASES_EXPORT_FREE && row->case_id == case_id) return row;
    }
    return NULL;
}

const cases_export_row *cases_export_of_hash(const cases_export_book *book, const uint8_t hash[CASES_HASH_BYTES]) {
    for (uint32_t index = 0; index < CASES_EXPORT_ROWS; index++) {
        const cases_export_row *row = &book->rows[index];
        if (row->phase == CASES_EXPORT_READY && memcmp(row->hash, hash, CASES_HASH_BYTES) == 0) return row;
    }
    return NULL;
}

const cases_export_row *cases_export_of_stream(const cases_export_book *book, uint64_t stream) {
    for (uint32_t index = 0; index < CASES_EXPORT_ROWS; index++) {
        const cases_export_row *row = &book->rows[index];
        if (row->phase == CASES_EXPORT_ASKED && row->stream == stream) return row;
    }
    return NULL;
}

bool cases_export_ready(const cases_export_row *row, int64_t now_us) {
    return row != NULL && row->phase == CASES_EXPORT_READY && now_us < cases_export_until(row->asked_us);
}

bool cases_export_waiting(const cases_export_row *row, int64_t now_us) {
    return row != NULL && row->phase == CASES_EXPORT_ASKED && now_us < row->asked_us + (int64_t)CASES_EXPORT_OPEN_S * MICROS;
}

bool cases_export_held(const cases_export_book *book) {
    for (uint32_t index = 0; index < CASES_EXPORT_ROWS; index++) {
        if (book->rows[index].phase == CASES_EXPORT_READY) return true;
    }
    return false;
}

static uint32_t place_of(const cases_export_book *book, uint32_t case_id, int64_t now_us) {
    uint32_t place = CASES_EXPORT_ROWS;
    for (uint32_t index = 0; index < CASES_EXPORT_ROWS; index++) {
        const cases_export_row *row = &book->rows[index];
        if (row->phase != CASES_EXPORT_FREE && row->case_id == case_id) return index;
        if (row->phase != CASES_EXPORT_READY && !cases_export_waiting(row, now_us) && place == CASES_EXPORT_ROWS) place = index;
    }
    return place;
}

uint32_t cases_export_room(const cases_export_book *book, uint32_t case_id, int64_t now_us) {
    uint32_t waiting = 0;
    if (place_of(book, case_id, now_us) == CASES_EXPORT_ROWS) return CASES_EXPORT_NO_PLACE;
    for (uint32_t index = 0; index < CASES_EXPORT_ROWS; index++) waiting += cases_export_waiting(&book->rows[index], now_us) ? 1u : 0u;
    return waiting < CASES_EXPORT_OPEN ? CASES_EXPORT_ROOM : CASES_EXPORT_BUSY;
}

void cases_export_book_on_started(cases_export_book *state, const ev_head *head, const ev_started *event) {
    (void)head;
    *state = (cases_export_book){.starts = event->starts};
}

void cases_export_book_on_write(cases_export_book *state, const ev_head *head, const export_write *event) {
    uint32_t place = place_of(state, event->case_id, head->time_us);
    if (event->starts != state->starts || event->case_id == 0u || place == CASES_EXPORT_ROWS) {
        if (state->dropped < UINT32_MAX) state->dropped++;
        return;
    }
    state->rows[place] = (cases_export_row){.stream = event->stream, .asked_us = head->time_us, .case_id = event->case_id,
                                            .editor = event->editor, .phase = CASES_EXPORT_ASKED};
}

void cases_export_book_on_written(cases_export_book *state, const ev_head *head, const export_written *event) {
    const cases_export_row *found = cases_export_of_stream(state, event->stream);
    (void)head;
    if (event->starts != state->starts || found == NULL) return;
    for (uint32_t index = 0; index < CASES_EXPORT_ROWS; index++) {
        cases_export_row *row = &state->rows[index];
        if (row != found) continue;
        row->outcome = event->outcome;
        row->phase = event->outcome == EXPORT_OK ? CASES_EXPORT_READY : CASES_EXPORT_FAILED;
        row->bytes = event->bytes;
        memcpy(row->hash, event->hash, CASES_HASH_BYTES);
    }
}

void cases_export_book_on_drop(cases_export_book *state, const ev_head *head, const export_drop *event) {
    (void)head;
    if (event->starts != state->starts) return;
    for (uint32_t index = 0; index < CASES_EXPORT_ROWS; index++) {
        cases_export_row *row = &state->rows[index];
        if (row->phase == CASES_EXPORT_READY && memcmp(row->hash, event->hash, CASES_HASH_BYTES) == 0) *row = (cases_export_row){0};
    }
}

void cases_export_book_on_erased(cases_export_book *state, const ev_head *head, const cases_erased *event, ev_bytes tail) {
    (void)event;
    (void)tail;
    state->erased_seq = head->seq;
}
