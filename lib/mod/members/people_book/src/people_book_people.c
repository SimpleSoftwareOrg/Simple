#include <limits.h>
#include <string.h>

#include "lib/mod/members/people_book/src/people_book_glue.h"
#include "lib/mod/members/people_book/src/people_book_inner.h"

bool people_read_lists(const ev_view *view, people_lists *lists) {
    lists->members = people_book_read_members(view);
    lists->teams = people_book_read_teams(view);
    lists->invites = people_book_read_invites(view);
    lists->owners = people_book_read_owners(view);
    return lists->members != NULL && lists->teams != NULL && lists->invites != NULL && lists->owners != NULL;
}

bool people_text_fits(const people_text *text) {
    if (text->address_bytes > PEOPLE_ADDRESS_HELD_MOST || text->name_bytes > PEOPLE_NAME_HELD_MOST) return false;
    return text->bytes != NULL && (uint32_t)text->address_bytes + text->name_bytes <= text->length;
}

void people_text_put(char address[PEOPLE_ADDRESS_HELD_MOST], char name[PEOPLE_NAME_HELD_MOST], const people_text *text) {
    memset(address, 0, PEOPLE_ADDRESS_HELD_MOST);
    memset(name, 0, PEOPLE_NAME_HELD_MOST);
    memcpy(address, text->bytes, text->address_bytes);
    memcpy(name, text->bytes + text->address_bytes, text->name_bytes);
}

static people_person *row_of(people_members *state, uint32_t person) {
    const people_person *found = people_person_of(state, person);
    return found == NULL ? NULL : &state->rows[found - state->rows];
}

static uint8_t mark_part(uint64_t number, int64_t time_us, uint32_t place) {
    return (number ^ (uint64_t)time_us) >> (place * CHAR_BIT) & UINT8_MAX;
}

static void mark_event(people_person *row, const ev_head *head) {
    for (uint32_t place = 0; place < PEOPLE_MADE_BY_BYTES; place++) row->made_by[place] = mark_part(head->seq, head->time_us, place);
}

static bool made_in_this_step(const people_person *row, const ev_head *head) {
    if (head->cause == 0u) return false;
    for (uint32_t place = 0; place < PEOPLE_MADE_BY_BYTES; place++) {
        if (row->made_by[place] != mark_part(head->cause, head->time_us, place)) return false;
    }
    return true;
}

void people_write_person(people_person *row, const people_person_added *event, const people_text *text) {
    memset(row, 0, sizeof *row);
    row->person = event->person;
    row->address_bytes = event->address_bytes;
    row->name_bytes = event->name_bytes;
    row->digest_key = event->digest_key;
    row->held = event->held;
    row->seal_version = event->seal_version;
    memcpy(row->address_digest, event->address_digest, sizeof row->address_digest);
    people_text_put(row->address, row->name, text);
}

void people_reseal_person(people_person *row, const people_person_sealed *event, const people_text *text) {
    row->address_bytes = event->address_bytes;
    row->name_bytes = event->name_bytes;
    row->digest_key = event->digest_key;
    row->held = event->held;
    row->seal_version = event->seal_version;
    memcpy(row->address_digest, event->address_digest, sizeof row->address_digest);
    people_text_put(row->address, row->name, text);
}

bool people_keeps_right(const people_person *row, const people_owners *owners) {
    if (row->owner == 0u || row->digest_key != owners->digest_key) return row->owner != 0u;
    return people_on_the_list(owners, (people_address){row->address_digest, row->digest_key});
}

void people_book_members_on_owners_set(people_members *state, const ev_head *head, const people_owners_set *event, ev_bytes tail) {
    people_owners owners;
    (void)head;
    people_owners_take(&owners, event, tail);
    for (uint32_t index = 0; index < people_held(state); index++) {
        if (!people_keeps_right(&state->rows[index], &owners)) state->rows[index].owner = 0;
    }
}

bool people_acceptance_counts(const people_members *members, const people_owner_accepted *event) {
    const people_person *row = people_person_of(members, event->person);
    if (row == NULL || row->owner != 0u) return false;
    if (event->how == PEOPLE_BY_TOUCH) return event->act != 0u;
    return event->act == 0u && people_owner_count(members) == 0u;
}

void people_book_members_on_owner_accepted(people_members *state, const ev_head *head, const people_owner_accepted *event) {
    people_person *row = row_of(state, event->person);
    if (row == NULL || !people_acceptance_counts(state, event)) return;
    row->owner = 1;
    mark_event(row, head);
}

void people_book_members_on_person_added(people_members *state, const ev_head *head, const people_person_added *event, ev_bytes tail) {
    people_text text = {tail.bytes, tail.len, event->address_bytes, event->name_bytes};
    bool counts = people_room_for(state, event) == PEOPLE_ALLOWED && people_text_fits(&text);
    if (event->person > state->last) state->last = event->person;
    if (!counts) return;
    people_write_person(&state->rows[state->count], event, &text);
    mark_event(&state->rows[state->count], head);
    state->count++;
}

bool people_takes_back(const people_person *row, const ev_head *head, const people_person_removed *event) {
    return event->why == PEOPLE_TAKEN_OUT && event->by_person == event->person && made_in_this_step(row, head);
}

bool people_removal_counts(const people_members *members, const ev_head *head, const people_person_removed *event) {
    const people_person *row = people_person_of(members, event->person);
    if (row == NULL) return false;
    return row->owner == 0u || people_owner_count(members) > 1u || people_takes_back(row, head, event);
}

void people_book_members_on_person_removed(people_members *state, const ev_head *head, const people_person_removed *event) {
    people_person *row = row_of(state, event->person);
    uint32_t last = people_held(state) - 1u;
    if (row == NULL || !people_removal_counts(state, head, event)) return;
    memmove(row, row + 1, (size_t)(&state->rows[last] - row) * sizeof *row);
    memset(&state->rows[last], 0, sizeof *row);
    state->count = last;
}

void people_book_members_on_person_sealed(people_members *state, const ev_head *head, const people_person_sealed *event, ev_bytes tail) {
    people_text text = {tail.bytes, tail.len, event->address_bytes, event->name_bytes};
    (void)head;
    if (people_may_seal(state, event) != PEOPLE_ALLOWED || !people_text_fits(&text)) return;
    people_reseal_person(row_of(state, event->person), event, &text);
}
