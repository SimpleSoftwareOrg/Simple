#include <string.h>

#include "systems/pictures/sets/picture_book/src/picture_book_glue.h"
#include "systems/pictures/sets/picture_book/src/picture_book_internal.h"

static uint32_t ends_index(const picture_book_book *book, const uint8_t *event_id) {
    for (uint32_t index = 0; index < PICTURE_BOOK_ENDS; index++) {
        if (memcmp(book->ends[index].event_id, event_id, SETS_SUBJECT_BYTES) == 0) return index;
    }
    return PICTURE_BOOK_ENDS;
}

const picture_book_end *picture_book_end_of(const picture_book_book *book, const uint8_t *event_id) {
    uint32_t index = ends_index(book, event_id);
    return index < PICTURE_BOOK_ENDS ? &book->ends[index] : NULL;
}

static uint32_t ends_room(const picture_book_book *book, int64_t now_s) {
    uint32_t chosen = PICTURE_BOOK_ENDS;
    for (uint32_t index = 0; index < PICTURE_BOOK_ENDS; index++) {
        const picture_book_end *end = &book->ends[index];
        if (!picture_book_filled(end->event_id, SETS_SUBJECT_BYTES)) return index;
        if (end->end_s > now_s) continue;
        if (chosen == PICTURE_BOOK_ENDS || end->end_s < book->ends[chosen].end_s) chosen = index;
    }
    return chosen;
}

static void ends_add(picture_book_book *book, const picture_book_end *added, int64_t now_s) {
    uint32_t index = ends_room(book, now_s);
    if (index >= PICTURE_BOOK_ENDS) {
        if (added->end_s > now_s) book->counts.ends_refused++;
        return;
    }
    picture_book_end *place = &book->ends[index];
    bool held = picture_book_filled(place->event_id, SETS_SUBJECT_BYTES);
    if (held && added->end_s <= place->end_s) return;
    *place = *added;
}

static void ends_tell_set(picture_book_book *book, const picture_book_end *told) {
    picture_book_set *set = picture_book_held(book, SETS_SUBJECT_NIGHT, told->event_id);
    if (set == NULL || (set->end_known != 0 && told->time_us < set->end_us)) return;
    set->end_known = 1;
    set->end_s = told->end_s;
    set->end_us = told->time_us;
}

void picture_book_book_on_event_set(picture_book_book *state, const ev_head *head, const calendar_event_set *event) {
    if (!picture_book_filled(event->event_id, SETS_SUBJECT_BYTES)) {
        state->counts.malformed++;
        return;
    }
    picture_book_end told = {.end_s = event->end_utc, .time_us = head->time_us};
    memcpy(told.event_id, event->event_id, sizeof told.event_id);
    ends_tell_set(state, &told);
    uint32_t index = ends_index(state, event->event_id);
    if (index >= PICTURE_BOOK_ENDS) {
        ends_add(state, &told, picture_book_seconds(head->time_us));
    } else if (told.time_us >= state->ends[index].time_us) {
        state->ends[index] = told;
    }
}
