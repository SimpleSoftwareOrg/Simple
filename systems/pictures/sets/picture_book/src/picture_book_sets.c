#include <string.h>

#include "systems/pictures/sets/picture_book/src/picture_book_internal.h"

enum { SETS_SECOND_US = 1000000 };

int64_t picture_book_seconds(int64_t time_us) {
    int64_t seconds = time_us / SETS_SECOND_US;
    return time_us % SETS_SECOND_US < 0 ? seconds - 1 : seconds;
}

static uint32_t sets_index(const picture_book_book *book, uint8_t kind, const uint8_t *subject) {
    for (uint32_t index = 0; index < PICTURE_BOOK_SETS; index++) {
        const picture_book_set *set = &book->sets[index];
        if (set->subject_kind == kind && memcmp(set->subject, subject, SETS_SUBJECT_BYTES) == 0) return index;
    }
    return PICTURE_BOOK_SETS;
}

static bool sets_over(const picture_book_set *set, int64_t now_s) {
    return set->end_known != 0 && set->end_s <= now_s;
}

static uint32_t sets_room(const picture_book_book *book, int64_t now_us) {
    int64_t now_s = picture_book_seconds(now_us);
    uint32_t chosen = PICTURE_BOOK_SETS;
    for (uint32_t index = 0; index < PICTURE_BOOK_SETS; index++) {
        const picture_book_set *set = &book->sets[index];
        if (set->subject_kind == 0) return index;
        if (!sets_over(set, now_s)) continue;
        if (chosen == PICTURE_BOOK_SETS || set->end_s < book->sets[chosen].end_s) chosen = index;
    }
    return chosen;
}

picture_book_set *picture_book_over_with_note(picture_book_book *book, int64_t now_us) {
    int64_t now_s = picture_book_seconds(now_us);
    picture_book_set *chosen = NULL;
    for (uint32_t index = 0; index < PICTURE_BOOK_SETS; index++) {
        picture_book_set *set = &book->sets[index];
        if (set->note == 0 || !sets_over(set, now_s)) continue;
        if (chosen == NULL || set->end_s < chosen->end_s) chosen = set;
    }
    return chosen;
}

const picture_book_set *picture_book_find(const picture_book_book *book, uint8_t kind, const uint8_t *subject) {
    if (kind < SETS_SUBJECT_NIGHT || kind > SETS_SUBJECT_MONTH) return NULL;
    uint32_t index = sets_index(book, kind, subject);
    return index < PICTURE_BOOK_SETS ? &book->sets[index] : NULL;
}

picture_book_set *picture_book_held(picture_book_book *book, uint8_t kind, const uint8_t *subject) {
    uint32_t index = sets_index(book, kind, subject);
    return index < PICTURE_BOOK_SETS ? &book->sets[index] : NULL;
}

bool picture_book_has_room(const picture_book_book *book, uint8_t kind, const uint8_t *subject, int64_t now_us) {
    if (!picture_book_subject_valid(kind, subject)) return false;
    return picture_book_find(book, kind, subject) != NULL || sets_room(book, now_us) < PICTURE_BOOK_SETS;
}

void picture_book_drop_note(picture_book_book *book, picture_book_set *set) {
    if (set->note >= 1 && set->note <= PICTURE_BOOK_NOTES) memset(&book->notes[set->note - 1], 0, sizeof book->notes[0]);
    set->note = 0;
}

static void sets_learn_end(const picture_book_book *book, picture_book_set *set) {
    if (set->subject_kind != SETS_SUBJECT_NIGHT) {
        set->end_known = picture_book_span_end(set->subject_kind, set->subject, &set->end_s) ? 1 : 0;
        return;
    }
    const picture_book_end *end = picture_book_end_of(book, set->subject);
    if (end == NULL) return;
    set->end_known = 1;
    set->end_s = end->end_s;
    set->end_us = end->time_us;
}

picture_book_set *picture_book_take(picture_book_book *book, picture_book_subject subject, int64_t now_us) {
    picture_book_set *held = picture_book_held(book, subject.kind, subject.bytes);
    if (held != NULL) return held;
    uint32_t index = sets_room(book, now_us);
    if (index >= PICTURE_BOOK_SETS) {
        book->counts.sets_refused++;
        return NULL;
    }
    picture_book_set *set = &book->sets[index];
    picture_book_drop_note(book, set);
    memset(set, 0, sizeof *set);
    set->subject_kind = subject.kind;
    memcpy(set->subject, subject.bytes, sizeof set->subject);
    sets_learn_end(book, set);
    return set;
}

void picture_book_tidy(picture_book_set *set) {
    if (set->note != 0) return;
    for (uint32_t index = 0; index < PICTURE_BOOK_PLACES; index++) {
        if (set->places[index].size != 0) return;
    }
    memset(set, 0, sizeof *set);
}

static uint32_t sets_place_index(const picture_book_set *set, uint8_t size) {
    for (uint32_t index = 0; index < PICTURE_BOOK_PLACES; index++) {
        if (set->places[index].size == size) return index;
    }
    return PICTURE_BOOK_PLACES;
}

const picture_book_place *picture_book_place_of(const picture_book_set *set, uint8_t size) {
    if (set == NULL || !picture_book_size_valid(size)) return NULL;
    uint32_t index = sets_place_index(set, size);
    return index < PICTURE_BOOK_PLACES ? &set->places[index] : NULL;
}

picture_book_place *picture_book_held_place(picture_book_set *set, uint8_t size) {
    uint32_t index = sets_place_index(set, size);
    return index < PICTURE_BOOK_PLACES ? &set->places[index] : NULL;
}

picture_book_place *picture_book_take_place(picture_book_set *set, uint8_t size) {
    picture_book_place *held = picture_book_held_place(set, size);
    if (held != NULL) return held;
    picture_book_place *place = picture_book_held_place(set, SETS_SIZE_NONE);
    if (place != NULL) place->size = size;
    return place;
}

const picture_book_note *picture_book_note_of(const picture_book_book *book, const picture_book_set *set) {
    if (set == NULL || set->note < 1 || set->note > PICTURE_BOOK_NOTES) return NULL;
    return &book->notes[set->note - 1];
}
