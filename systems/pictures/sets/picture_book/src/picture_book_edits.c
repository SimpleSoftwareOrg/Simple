#include <string.h>

#include "systems/pictures/sets/picture_book/src/picture_book_glue.h"
#include "systems/pictures/sets/picture_book/src/picture_book_internal.h"

static picture_book_picture edits_picture(const ev_head *head, const sets_attached *event) {
    picture_book_picture picture = {.time_us = head->time_us, .bytes = event->bytes, .small_bytes = event->small_bytes,
                                    .person = event->person, .source = event->source};
    memcpy(picture.hash, event->hash, sizeof picture.hash);
    memcpy(picture.small, event->small, sizeof picture.small);
    memcpy(picture.inputs, event->inputs, sizeof picture.inputs);
    return picture;
}

static void edits_set_aside(picture_book_place *place, int64_t now_us) {
    if (place->current.bytes == 0) return;
    picture_book_earlier earlier = {.left_us = now_us, .bytes = place->current.bytes};
    memcpy(earlier.hash, place->current.hash, sizeof earlier.hash);
    memcpy(earlier.small, place->current.small, sizeof earlier.small);
    place->earlier = earlier;
}

void picture_book_book_on_attached(picture_book_book *state, const ev_head *head, const sets_attached *event) {
    if (!picture_book_attached_valid(event)) {
        state->counts.malformed++;
        return;
    }
    picture_book_set *set = picture_book_take(state, (picture_book_subject){event->subject_kind, event->subject}, head->time_us);
    if (set == NULL) return;
    picture_book_place *place = picture_book_take_place(set, event->size);
    if (place == NULL) {
        state->counts.places_refused++;
        return;
    }
    if (!picture_book_same_hash(place->current.hash, event->hash)) {
        edits_set_aside(place, head->time_us);
        picture_book_drop_note(state, set);
    }
    place->current = edits_picture(head, event);
}

static bool edits_note_valid(const sets_note_set *event, ev_bytes tail) {
    if (event->person == 0 || event->text_bytes > SETS_NOTE_MAX || tail.len != event->text_bytes) return false;
    return picture_book_subject_valid(event->subject_kind, event->subject);
}

static uint8_t edits_free_note(picture_book_book *book, int64_t now_us) {
    for (uint8_t number = 1; number <= PICTURE_BOOK_NOTES; number++) {
        if (book->notes[number - 1].held == 0) return number;
    }
    picture_book_set *over = picture_book_over_with_note(book, now_us);
    if (over == NULL) return 0;
    uint8_t freed = over->note;
    picture_book_drop_note(book, over);
    picture_book_tidy(over);
    return freed;
}

static void edits_take_note_back(picture_book_book *book, const sets_note_set *event) {
    picture_book_set *set = picture_book_held(book, event->subject_kind, event->subject);
    if (set == NULL) return;
    picture_book_drop_note(book, set);
    picture_book_tidy(set);
}

static void edits_write_note(picture_book_note *note, const ev_head *head, const sets_note_set *event, ev_bytes tail) {
    memset(note, 0, sizeof *note);
    note->time_us = head->time_us;
    note->person = event->person;
    note->text_bytes = event->text_bytes;
    note->held = 1;
    memcpy(note->text, tail.bytes, event->text_bytes);
}

static void edits_keep_note(picture_book_book *book, const ev_head *head, const sets_note_set *event, ev_bytes tail) {
    picture_book_set *held = picture_book_held(book, event->subject_kind, event->subject);
    uint8_t number = held != NULL && held->note != 0 ? held->note : edits_free_note(book, head->time_us);
    if (number == 0) {
        book->counts.notes_refused++;
        return;
    }
    picture_book_set *set = picture_book_take(book, (picture_book_subject){event->subject_kind, event->subject}, head->time_us);
    if (set == NULL) return;
    set->note = number;
    edits_write_note(&book->notes[number - 1], head, event, tail);
}

void picture_book_book_on_note_set(picture_book_book *state, const ev_head *head, const sets_note_set *event, ev_bytes tail) {
    if (!edits_note_valid(event, tail)) {
        state->counts.malformed++;
    } else if (event->text_bytes == 0) {
        edits_take_note_back(state, event);
    } else {
        edits_keep_note(state, head, event, tail);
    }
}

static bool edits_waiver_valid(const sets_size_waived *event) {
    if (event->person == 0 || event->waived > 1 || !picture_book_size_valid(event->size)) return false;
    return picture_book_subject_valid(event->subject_kind, event->subject);
}

static void edits_want_again(picture_book_book *book, const sets_size_waived *event) {
    picture_book_set *set = picture_book_held(book, event->subject_kind, event->subject);
    picture_book_place *place = set == NULL ? NULL : picture_book_held_place(set, event->size);
    if (place == NULL) return;
    place->waived = 0;
    if (place->current.bytes == 0) memset(place, 0, sizeof *place);
    picture_book_tidy(set);
}

void picture_book_book_on_size_waived(picture_book_book *state, const ev_head *head, const sets_size_waived *event) {
    if (!edits_waiver_valid(event)) {
        state->counts.malformed++;
        return;
    }
    if (event->waived == 0) {
        edits_want_again(state, event);
        return;
    }
    picture_book_set *set = picture_book_take(state, (picture_book_subject){event->subject_kind, event->subject}, head->time_us);
    if (set == NULL) return;
    picture_book_place *place = picture_book_take_place(set, event->size);
    if (place == NULL) {
        state->counts.places_refused++;
        return;
    }
    place->waived = 1;
}
