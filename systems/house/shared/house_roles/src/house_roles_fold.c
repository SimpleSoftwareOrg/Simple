#include <stdbool.h>
#include <stdint.h>
#include <string.h>

#include "systems/house/shared/house_roles/src/house_roles_glue.h"

static void unapplied(house_roles_book *state) {
    if (state->unapplied < UINT32_MAX) state->unapplied++;
}

static house_roles_person *known(house_roles_book *state, uint32_t person) {
    if (person == 0u || person > HOUSE_ROLES_PEOPLE) return NULL;
    if (state->people[person - 1u].number != person) return NULL;
    return &state->people[person - 1u];
}

static bool text_fits(ev_bytes tail, uint32_t first, uint32_t second) {
    if (first > HOUSE_ROLES_TEXT || second > HOUSE_ROLES_TEXT) return false;
    if (tail.bytes == NULL && tail.len != 0u) return false;
    return tail.len == first + second;
}

static void store(char *field, uint8_t *length, const unsigned char *bytes, uint32_t count) {
    memset(field, 0, HOUSE_ROLES_TEXT);
    if (count > 0u) memcpy(field, bytes, count);
    *length = count & UINT8_MAX;
}

void house_roles_book_on_added(house_roles_book *state, const ev_head *head, const people_added *event, ev_bytes tail) {
    house_roles_person *record;
    (void)head;
    if (event->person == 0u || event->person > HOUSE_ROLES_PEOPLE || !text_fits(tail, event->name_bytes, event->email_bytes)) {
        unapplied(state);
        return;
    }
    record = &state->people[event->person - 1u];
    record->number = event->person;
    record->active = 1;
    record->reserved = 0;
    store(record->name, &record->name_bytes, tail.bytes, event->name_bytes);
    store(record->email, &record->email_bytes, tail.bytes + event->name_bytes, event->email_bytes);
}

void house_roles_book_on_named(house_roles_book *state, const ev_head *head, const people_named *event, ev_bytes tail) {
    house_roles_person *record = known(state, event->person);
    (void)head;
    if (record == NULL || !text_fits(tail, event->name_bytes, 0)) {
        unapplied(state);
        return;
    }
    store(record->name, &record->name_bytes, tail.bytes, event->name_bytes);
}

void house_roles_book_on_email_set(house_roles_book *state, const ev_head *head, const people_email_set *event, ev_bytes tail) {
    house_roles_person *record = known(state, event->person);
    (void)head;
    if (record == NULL || !text_fits(tail, 0, event->email_bytes)) {
        unapplied(state);
        return;
    }
    store(record->email, &record->email_bytes, tail.bytes, event->email_bytes);
}

void house_roles_book_on_removed(house_roles_book *state, const ev_head *head, const people_removed *event) {
    house_roles_person *record = known(state, event->person);
    (void)head;
    if (record == NULL) {
        unapplied(state);
        return;
    }
    record->active = 0;
}
