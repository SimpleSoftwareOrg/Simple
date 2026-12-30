#include <stdbool.h>
#include <stdint.h>
#include <string.h>

#include "lib/base/core/narrow.h"
#include "lib/rt/evcontract/evsource.h"
#include "systems/screens/book/screens_people/src/screens_people_glue.h"

static void unapplied(screens_people_book *state) {
    if (state->unapplied < UINT32_MAX) state->unapplied++;
}

static screens_people_person *slot(screens_people_book *state, uint32_t person) {
    if (person == 0u || person > SCREENS_PEOPLE_PEOPLE) return NULL;
    state->people[person - 1u].number = person;
    return &state->people[person - 1u];
}

static bool text_fits(ev_bytes tail, uint32_t first, uint32_t second) {
    if (first > SCREENS_PEOPLE_TEXT || second > SCREENS_PEOPLE_TEXT) return false;
    if (tail.bytes == NULL && tail.len != 0u) return false;
    return tail.len == first + second;
}

static bool newest(screens_people_person *record, uint8_t part, uint64_t *kept_seq, uint64_t seq) {
    if ((record->held & part) != 0u && seq < *kept_seq) return false;
    record->held |= part;
    *kept_seq = seq;
    return true;
}

static void store(char *field, uint8_t *length, const unsigned char *bytes, uint32_t count) {
    memset(field, 0, SCREENS_PEOPLE_TEXT);
    if (count > 0u) memcpy(field, bytes, count);
    *length = core_at_most_u8(count, SCREENS_PEOPLE_TEXT);
}

static void set_name(screens_people_person *record, uint64_t seq, const unsigned char *bytes, uint32_t count) {
    if (newest(record, SCREENS_PEOPLE_HAS_NAME, &record->name_seq, seq)) store(record->name, &record->name_bytes, bytes, count);
}

static void set_email(screens_people_person *record, uint64_t seq, const unsigned char *bytes, uint32_t count) {
    if (newest(record, SCREENS_PEOPLE_HAS_EMAIL, &record->email_seq, seq)) store(record->email, &record->email_bytes, bytes, count);
}

static void set_active(screens_people_person *record, uint64_t seq, uint8_t active) {
    if (newest(record, SCREENS_PEOPLE_HAS_ACTIVE, &record->active_seq, seq)) record->active = active;
}

void screens_people_book_on_added(screens_people_book *state, const ev_head *head, const people_added *event, ev_bytes tail) {
    screens_people_person *record;
    if (event->person == 0u || event->person > SCREENS_PEOPLE_PEOPLE || !text_fits(tail, event->name_bytes, event->email_bytes)) {
        unapplied(state);
        return;
    }
    record = slot(state, event->person);
    set_active(record, ev_source_seq(head), 1);
    set_name(record, ev_source_seq(head), tail.bytes, event->name_bytes);
    set_email(record, ev_source_seq(head), tail.bytes + event->name_bytes, event->email_bytes);
}

void screens_people_book_on_named(screens_people_book *state, const ev_head *head, const people_named *event, ev_bytes tail) {
    if (event->person == 0u || event->person > SCREENS_PEOPLE_PEOPLE || !text_fits(tail, event->name_bytes, 0)) {
        unapplied(state);
        return;
    }
    set_name(slot(state, event->person), ev_source_seq(head), tail.bytes, event->name_bytes);
}

void screens_people_book_on_email_set(screens_people_book *state, const ev_head *head, const people_email_set *event, ev_bytes tail) {
    if (event->person == 0u || event->person > SCREENS_PEOPLE_PEOPLE || !text_fits(tail, 0, event->email_bytes)) {
        unapplied(state);
        return;
    }
    set_email(slot(state, event->person), ev_source_seq(head), tail.bytes, event->email_bytes);
}

void screens_people_book_on_removed(screens_people_book *state, const ev_head *head, const people_removed *event) {
    screens_people_person *record = slot(state, event->person);
    if (record == NULL) {
        unapplied(state);
        return;
    }
    set_active(record, ev_source_seq(head), 0);
}
