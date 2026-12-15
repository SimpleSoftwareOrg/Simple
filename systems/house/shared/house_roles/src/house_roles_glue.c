#include <stddef.h>
#include <string.h>

#include "systems/house/shared/house_roles/src/house_roles_glue.h"

static void house_roles_book_thunk_added(void *state, const ev_head *head, const unsigned char *payload) {
    people_added event;
    memcpy(&event, payload, sizeof event);
    uint32_t fixed = sizeof event;
    ev_bytes tail = {.bytes = payload + fixed, .len = head->len - fixed};
    house_roles_book_on_added(state, head, &event, tail);
}

static void house_roles_book_thunk_named(void *state, const ev_head *head, const unsigned char *payload) {
    people_named event;
    memcpy(&event, payload, sizeof event);
    uint32_t fixed = sizeof event;
    ev_bytes tail = {.bytes = payload + fixed, .len = head->len - fixed};
    house_roles_book_on_named(state, head, &event, tail);
}

static void house_roles_book_thunk_email_set(void *state, const ev_head *head, const unsigned char *payload) {
    people_email_set event;
    memcpy(&event, payload, sizeof event);
    uint32_t fixed = sizeof event;
    ev_bytes tail = {.bytes = payload + fixed, .len = head->len - fixed};
    house_roles_book_on_email_set(state, head, &event, tail);
}

static void house_roles_book_thunk_removed(void *state, const ev_head *head, const unsigned char *payload) {
    people_removed event;
    memcpy(&event, payload, sizeof event);
    house_roles_book_on_removed(state, head, &event);
}

static void house_roles_book_thunk_owners_seeded(void *state, const ev_head *head, const unsigned char *payload) {
    people_owners_seeded event;
    memcpy(&event, payload, sizeof event);
    uint32_t fixed = sizeof event;
    ev_bytes tail = {.bytes = payload + fixed, .len = head->len - fixed};
    house_roles_book_on_owners_seeded(state, head, &event, tail);
}

static const ev_fold house_roles_book_folds[] = {
    {.kind = HOUSE_FOREIGN_PEOPLE_ADDED, .least = sizeof(people_added), .entry = &people_added_entry,
     .fold = house_roles_book_thunk_added},
    {.kind = HOUSE_FOREIGN_PEOPLE_NAMED, .least = sizeof(people_named), .entry = &people_named_entry,
     .fold = house_roles_book_thunk_named},
    {.kind = HOUSE_FOREIGN_PEOPLE_EMAIL_SET, .least = sizeof(people_email_set), .entry = &people_email_set_entry,
     .fold = house_roles_book_thunk_email_set},
    {.kind = HOUSE_FOREIGN_PEOPLE_REMOVED, .least = sizeof(people_removed), .entry = &people_removed_entry,
     .fold = house_roles_book_thunk_removed},
    {.kind = HOUSE_FOREIGN_PEOPLE_OWNERS_SEEDED, .least = sizeof(people_owners_seeded), .entry = &people_owners_seeded_entry,
     .fold = house_roles_book_thunk_owners_seeded},
};

static const ev_selector house_roles_selectors[] = {
    {.name = "house.roles", .offset = offsetof(house_roles_state, book), .bytes = sizeof(house_roles_book),
     .folds = house_roles_book_folds, .fold_count = sizeof house_roles_book_folds / sizeof house_roles_book_folds[0]},
};

const ev_module house_roles_module = {
    .name = "house.roles",
    .selectors = house_roles_selectors,
    .selector_count = sizeof house_roles_selectors / sizeof house_roles_selectors[0],
    .state_bytes = sizeof(house_roles_state),
};
