#include <stddef.h>
#include <string.h>

#include "systems/pictures/sets/picture_book/src/picture_book_glue.h"

static void picture_book_book_thunk_attached(void *state, const ev_head *head, const unsigned char *payload) {
    sets_attached event;
    memcpy(&event, payload, sizeof event);
    picture_book_book_on_attached(state, head, &event);
}

static void picture_book_book_thunk_ok_given(void *state, const ev_head *head, const unsigned char *payload) {
    sets_ok_given event;
    memcpy(&event, payload, sizeof event);
    uint32_t fixed = sizeof event;
    ev_bytes tail = {.bytes = payload + fixed, .len = head->len - fixed};
    picture_book_book_on_ok_given(state, head, &event, tail);
}

static void picture_book_book_thunk_ok_taken_back(void *state, const ev_head *head, const unsigned char *payload) {
    sets_ok_taken_back event;
    memcpy(&event, payload, sizeof event);
    picture_book_book_on_ok_taken_back(state, head, &event);
}

static void picture_book_book_thunk_note_set(void *state, const ev_head *head, const unsigned char *payload) {
    sets_note_set event;
    memcpy(&event, payload, sizeof event);
    uint32_t fixed = sizeof event;
    ev_bytes tail = {.bytes = payload + fixed, .len = head->len - fixed};
    picture_book_book_on_note_set(state, head, &event, tail);
}

static void picture_book_book_thunk_size_waived(void *state, const ev_head *head, const unsigned char *payload) {
    sets_size_waived event;
    memcpy(&event, payload, sizeof event);
    picture_book_book_on_size_waived(state, head, &event);
}

static void picture_book_book_thunk_event_set(void *state, const ev_head *head, const unsigned char *payload) {
    calendar_event_set event;
    memcpy(&event, payload, sizeof event);
    picture_book_book_on_event_set(state, head, &event);
}

static const ev_fold picture_book_book_folds[] = {
    {.kind = SETS_ATTACHED, .least = sizeof(sets_attached), .entry = &sets_attached_entry,
     .fold = picture_book_book_thunk_attached},
    {.kind = SETS_OK_GIVEN, .least = sizeof(sets_ok_given), .entry = &sets_ok_given_entry,
     .fold = picture_book_book_thunk_ok_given},
    {.kind = SETS_OK_TAKEN_BACK, .least = sizeof(sets_ok_taken_back), .entry = &sets_ok_taken_back_entry,
     .fold = picture_book_book_thunk_ok_taken_back},
    {.kind = SETS_NOTE_SET, .least = sizeof(sets_note_set), .entry = &sets_note_set_entry,
     .fold = picture_book_book_thunk_note_set},
    {.kind = SETS_SIZE_WAIVED, .least = sizeof(sets_size_waived), .entry = &sets_size_waived_entry,
     .fold = picture_book_book_thunk_size_waived},
    {.kind = PICTURES_FOREIGN_CALENDAR_EVENT_SET, .least = sizeof(calendar_event_set), .entry = &calendar_event_set_entry,
     .fold = picture_book_book_thunk_event_set},
};

static const ev_selector picture_book_selectors[] = {
    {.name = "sets.book", .offset = offsetof(picture_book_state, book), .bytes = sizeof(picture_book_book),
     .folds = picture_book_book_folds, .fold_count = sizeof picture_book_book_folds / sizeof picture_book_book_folds[0]},
};

const ev_module picture_book_module = {
    .name = "sets.book",
    .selectors = picture_book_selectors,
    .selector_count = sizeof picture_book_selectors / sizeof picture_book_selectors[0],
    .state_bytes = sizeof(picture_book_state),
};
