#include <stddef.h>
#include <string.h>

#include "systems/screens/book/screens_people/src/screens_people_glue.h"

static void screens_people_book_thunk_added(void *state, const ev_head *head, const unsigned char *payload) {
    people_added event;
    memcpy(&event, payload, sizeof event);
    uint32_t fixed = sizeof event;
    ev_bytes tail = {.bytes = payload + fixed, .len = head->len - fixed};
    screens_people_book_on_added(state, head, &event, tail);
}

static void screens_people_book_thunk_named(void *state, const ev_head *head, const unsigned char *payload) {
    people_named event;
    memcpy(&event, payload, sizeof event);
    uint32_t fixed = sizeof event;
    ev_bytes tail = {.bytes = payload + fixed, .len = head->len - fixed};
    screens_people_book_on_named(state, head, &event, tail);
}

static void screens_people_book_thunk_email_set(void *state, const ev_head *head, const unsigned char *payload) {
    people_email_set event;
    memcpy(&event, payload, sizeof event);
    uint32_t fixed = sizeof event;
    ev_bytes tail = {.bytes = payload + fixed, .len = head->len - fixed};
    screens_people_book_on_email_set(state, head, &event, tail);
}

static void screens_people_book_thunk_removed(void *state, const ev_head *head, const unsigned char *payload) {
    people_removed event;
    memcpy(&event, payload, sizeof event);
    screens_people_book_on_removed(state, head, &event);
}

static void screens_people_book_thunk_owners_seeded(void *state, const ev_head *head, const unsigned char *payload) {
    people_owners_seeded event;
    memcpy(&event, payload, sizeof event);
    uint32_t fixed = sizeof event;
    ev_bytes tail = {.bytes = payload + fixed, .len = head->len - fixed};
    screens_people_book_on_owners_seeded(state, head, &event, tail);
}

static const ev_fold screens_people_book_folds[] = {
    {.kind = SCREENS_FOREIGN_PEOPLE_ADDED, .least = sizeof(people_added), .entry = &people_added_entry,
     .fold = screens_people_book_thunk_added},
    {.kind = SCREENS_FOREIGN_PEOPLE_NAMED, .least = sizeof(people_named), .entry = &people_named_entry,
     .fold = screens_people_book_thunk_named},
    {.kind = SCREENS_FOREIGN_PEOPLE_EMAIL_SET, .least = sizeof(people_email_set), .entry = &people_email_set_entry,
     .fold = screens_people_book_thunk_email_set},
    {.kind = SCREENS_FOREIGN_PEOPLE_REMOVED, .least = sizeof(people_removed), .entry = &people_removed_entry,
     .fold = screens_people_book_thunk_removed},
    {.kind = SCREENS_FOREIGN_PEOPLE_OWNERS_SEEDED, .least = sizeof(people_owners_seeded), .entry = &people_owners_seeded_entry,
     .fold = screens_people_book_thunk_owners_seeded},
};

static const ev_selector screens_people_selectors[] = {
    {.name = "screens.people", .offset = offsetof(screens_people_state, book), .bytes = sizeof(screens_people_book),
     .folds = screens_people_book_folds, .fold_count = sizeof screens_people_book_folds / sizeof screens_people_book_folds[0]},
};

const ev_module screens_people_module = {
    .name = "screens.people",
    .selectors = screens_people_selectors,
    .selector_count = sizeof screens_people_selectors / sizeof screens_people_selectors[0],
    .state_bytes = sizeof(screens_people_state),
};
