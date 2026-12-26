#include <string.h>

#include "lib/mod/members/people_book/src/people_book_glue.h"
#include "lib/mod/members/people_book/src/people_book_inner.h"

static void drop_row(people_invites *state, people_invite *row) {
    uint32_t last = people_invites_held(state) - 1u;
    memmove(row, row + 1, (size_t)(&state->rows[last] - row) * sizeof *row);
    memset(&state->rows[last], 0, sizeof *row);
    state->count = last;
}

static void make_room(people_invites *state, people_address address, int64_t now_us) {
    uint32_t place = 0;
    while (place < people_invites_held(state)) {
        const people_invite *row = &state->rows[place];
        bool same = people_address_same((people_address){row->address_digest, row->digest_key}, address);
        if (same || !people_invite_good(row, now_us)) {
            drop_row(state, &state->rows[place]);
        } else {
            place++;
        }
    }
}

static void write_row(people_invite *row, const ev_head *head, const people_invite_made *event, const people_text *text) {
    memset(row, 0, sizeof *row);
    row->until_us = people_invite_end(event->until_us, head->time_us);
    row->invite = event->invite;
    row->by_person = event->by_person;
    row->address_bytes = event->address_bytes;
    row->name_bytes = event->name_bytes;
    row->digest_key = event->digest_key;
    row->held = event->held;
    row->seal_version = event->seal_version;
    memcpy(row->code_digest, event->code_digest, sizeof row->code_digest);
    memcpy(row->address_digest, event->address_digest, sizeof row->address_digest);
    people_text_put(row->address, row->name, text);
}

void people_book_invites_on_made(people_invites *state, const ev_head *head, const people_invite_made *event, ev_bytes tail) {
    people_text text = {tail.bytes, tail.len, event->address_bytes, event->name_bytes};
    bool counts = people_room_for_invite(state, event, head->time_us) == PEOPLE_ALLOWED && people_text_fits(&text);
    if (event->invite > state->last) state->last = event->invite;
    if (!counts) return;
    make_room(state, (people_address){event->address_digest, event->digest_key}, head->time_us);
    write_row(&state->rows[state->count], head, event, &text);
    state->count++;
}

void people_book_invites_on_ended(people_invites *state, const ev_head *head, const people_invite_ended *event) {
    const people_invite *row = people_invite_of(state, event->invite);
    (void)head;
    if (row != NULL) drop_row(state, &state->rows[row - state->rows]);
}

void people_book_invites_on_sealed(people_invites *state, const ev_head *head, const people_invite_sealed *event, ev_bytes tail) {
    people_text text = {tail.bytes, tail.len, event->address_bytes, event->name_bytes};
    const people_invite *found = people_invite_of(state, event->invite);
    people_invite *row;
    (void)head;
    if (found == NULL || people_change_fits_invite(state, event) != PEOPLE_ALLOWED || !people_text_fits(&text)) return;
    row = &state->rows[found - state->rows];
    row->address_bytes = event->address_bytes;
    row->name_bytes = event->name_bytes;
    row->digest_key = event->digest_key;
    row->held = event->held;
    row->seal_version = event->seal_version;
    memcpy(row->address_digest, event->address_digest, sizeof row->address_digest);
    people_text_put(row->address, row->name, &text);
}
