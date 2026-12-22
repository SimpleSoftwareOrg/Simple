#include <string.h>

#include "systems/pictures/sets/picture_book/src/picture_book_glue.h"
#include "systems/pictures/sets/picture_book/src/picture_book_internal.h"

uint32_t picture_book_next_number(const picture_book_book *book) {
    return book->last_number == UINT32_MAX ? 0 : book->last_number + 1;
}

static uint32_t oks_action_index(const picture_book_book *book, uint32_t number) {
    for (uint32_t index = 0; index < PICTURE_BOOK_ACTIONS; index++) {
        if (number != 0 && book->actions[index].number == number) return index;
    }
    return PICTURE_BOOK_ACTIONS;
}

static bool oks_names_current(const picture_book_place *place, const uint8_t *hash) {
    return place->current.bytes != 0 && picture_book_same_hash(place->current.hash, hash);
}

static void oks_give(picture_book_place *place, const picture_book_ok *given) {
    if (place->given.number != 0 && place->given.number != given->number) place->given_before = place->given;
    place->given = *given;
}

static void oks_apply_record(picture_book_book *book, const sets_ok_record *record, picture_book_ok given) {
    picture_book_set *set = picture_book_held(book, record->subject_kind, record->subject);
    memcpy(given.facts, record->facts, sizeof given.facts);
    for (uint32_t index = 0; index < record->size_count; index++) {
        const uint8_t *hash = record->hashes + (size_t)index * SETS_HASH_BYTES;
        picture_book_place *place = set == NULL ? NULL : picture_book_held_place(set, record->sizes[index]);
        if (place == NULL || !oks_names_current(place, hash)) {
            book->counts.stale_sizes++;
            continue;
        }
        memcpy(given.hash, hash, sizeof given.hash);
        oks_give(place, &given);
    }
}

void picture_book_book_on_ok_given(picture_book_book *state, const ev_head *head, const sets_ok_given *event, ev_bytes tail) {
    uint32_t number = picture_book_next_number(state);
    if (number == 0 || event->number != number || !picture_book_ok_valid(event, tail)) {
        state->counts.malformed++;
        return;
    }
    picture_book_ok given = {.time_us = head->time_us, .number = number, .person = event->person};
    for (uint32_t index = 0; index < event->set_count; index++) {
        sets_ok_record record;
        memcpy(&record, tail.bytes + index * sizeof record, sizeof record);
        oks_apply_record(state, &record, given);
    }
    state->last_number = number;
    state->actions[number % PICTURE_BOOK_ACTIONS] = (picture_book_action){
        .time_us = head->time_us, .number = number, .person = event->person, .set_count = event->set_count};
}

static void oks_take_from_place(picture_book_place *place, uint32_t number) {
    static const picture_book_ok none = {.number = 0};
    if (place->given_before.number == number) place->given_before = none;
    if (place->given.number != number) return;
    place->given = place->given_before;
    place->given_before = none;
}

void picture_book_book_on_ok_taken_back(picture_book_book *state, const ev_head *head, const sets_ok_taken_back *event) {
    uint32_t index = oks_action_index(state, event->number);
    if (event->person == 0 || index >= PICTURE_BOOK_ACTIONS || state->actions[index].taken_back != 0) {
        state->counts.undo_refused++;
        return;
    }
    picture_book_action *action = &state->actions[index];
    action->taken_back = 1;
    action->back_us = head->time_us;
    action->back_person = event->person;
    for (uint32_t set = 0; set < PICTURE_BOOK_SETS; set++) {
        for (uint32_t place = 0; place < PICTURE_BOOK_PLACES; place++) {
            oks_take_from_place(&state->sets[set].places[place], event->number);
        }
    }
}

picture_book_undo picture_book_undo_state(const picture_book_book *book, uint32_t number) {
    uint32_t index = oks_action_index(book, number);
    if (index >= PICTURE_BOOK_ACTIONS) return PICTURE_BOOK_UNDO_UNKNOWN;
    return book->actions[index].taken_back != 0 ? PICTURE_BOOK_UNDO_DONE : PICTURE_BOOK_UNDO_OPEN;
}

static bool oks_stands_on(const picture_book_set *set, uint32_t number) {
    for (uint32_t place = 0; place < PICTURE_BOOK_PLACES; place++) {
        if (set->places[place].given.number == number) return true;
    }
    return false;
}

const picture_book_set *picture_book_undo_next(const picture_book_book *book, uint32_t number, const picture_book_set *after) {
    if (picture_book_undo_state(book, number) != PICTURE_BOOK_UNDO_OPEN) return NULL;
    bool passed = after == NULL;
    for (uint32_t index = 0; index < PICTURE_BOOK_SETS; index++) {
        const picture_book_set *set = &book->sets[index];
        if (passed && oks_stands_on(set, number)) return set;
        if (set == after) passed = true;
    }
    return NULL;
}
