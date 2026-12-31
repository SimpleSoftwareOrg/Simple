#include <string.h>

#include "lib/base/core/narrow.h"
#include "lib/mod/passkeys/src/passkeys_glue.h"
#include "lib/mod/passkeys/src/passkeys_inner.h"

static passkeys_key *row_of(passkeys_keys *state, uint32_t key) {
    const passkeys_key *found = passkeys_key_of(state, key);
    return found == NULL ? NULL : &state->rows[found - state->rows];
}

static bool adding_counts(const passkeys_keys *state, const passkeys_added *event, ev_bytes tail) {
    passkeys_id key_id = {.bytes = tail.bytes, .length = event->id_bytes};
    if (event->key <= state->last || event->name_bytes > PASSKEYS_NAME_HELD_MOST) return false;
    if (tail.bytes == NULL || (uint32_t)event->id_bytes + event->name_bytes > tail.len) return false;
    if (event->how == PASSKEYS_BY_TOUCH && event->act == 0u) return false;
    return passkeys_may_add(state, event->person, key_id) == PASSKEYS_ALLOWED;
}

static void write_row(passkeys_key *row, const passkeys_added *event, ev_bytes tail) {
    memset(row, 0, sizeof *row);
    memcpy(row->point_x, event->point_x, sizeof row->point_x);
    memcpy(row->point_y, event->point_y, sizeof row->point_y);
    row->key = event->key;
    row->person = event->person;
    row->counter = event->counter;
    row->id_bytes = event->id_bytes;
    row->name_bytes = core_at_most_u8(event->name_bytes, PASSKEYS_NAME_HELD_MOST);
    row->name_held = event->name_held;
    row->seal_version = event->seal_version;
    row->flags = event->flags;
    memcpy(row->key_id, tail.bytes, event->id_bytes);
    memcpy(row->name, tail.bytes + event->id_bytes, event->name_bytes);
}

void passkeys_keys_on_added(passkeys_keys *state, const ev_head *head, const passkeys_added *event, ev_bytes tail) {
    bool counts = adding_counts(state, event, tail);
    (void)head;
    if (event->key > state->last) state->last = event->key;
    if (!counts) return;
    write_row(&state->rows[state->count], event, tail);
    state->count++;
}

void passkeys_keys_on_used(passkeys_keys *state, const ev_head *head, const passkeys_used *event) {
    passkeys_key *row = row_of(state, event->key);
    if (row == NULL || row->person != event->person) return;
    if (event->counter > row->counter) row->counter = event->counter;
    if (ev_time_known(head) && head->time_us > row->used_us) row->used_us = head->time_us;
    row->flags = event->flags;
}

void passkeys_keys_on_refused(passkeys_keys *state, const ev_head *head, const passkeys_refused *event) {
    passkeys_key *row = row_of(state, event->key);
    uint32_t day = ev_time_known(head) ? passkeys_day_of(head->time_us) : 0;
    if (row == NULL) return;
    if (day > row->refused_day) {
        if (core_narrow_u16(day, &row->refused_day)) row->refused = 0;
    }
    row->refused = event->times > UINT32_MAX - row->refused ? UINT32_MAX : row->refused + event->times;
}

bool passkeys_removal_counts(const passkeys_keys *keys, const passkeys_removed *event) {
    const passkeys_key *row = passkeys_key_of(keys, event->key);
    if (row == NULL || row->person != event->person) return false;
    return event->why != PASSKEYS_REMOVED_BY_HAND || passkeys_count_of(keys, event->person) > 1u;
}

void passkeys_keys_on_removed(passkeys_keys *state, const ev_head *head, const passkeys_removed *event) {
    passkeys_key *row = row_of(state, event->key);
    uint32_t last = passkeys_keys_held(state) - 1u;
    (void)head;
    if (row == NULL || !passkeys_removal_counts(state, event)) return;
    memmove(row, row + 1, (size_t)(&state->rows[last] - row) * sizeof *row);
    memset(&state->rows[last], 0, sizeof *row);
    state->count = last;
}
