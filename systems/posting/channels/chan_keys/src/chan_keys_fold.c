#include <string.h>

#include "systems/posting/channels/chan_keys/src/chan_keys_internal.h"
#include "systems/posting/shared/posting_keys/posting_keys.h"

static void chan_keys_count_unapplied(chan_keys_state *state) {
    if (state->unapplied < UINT32_MAX) state->unapplied += 1u;
}

static void chan_keys_mark_missing(chan_keys_row *row, const channels_key_changed *event) {
    row->change = 0u;
    if (row->is_set == 0u) return;
    row->is_set = 0u;
    row->has_previous = 0u;
    row->missing = 1u;
    row->missing_utc = event->at_utc;
    memset(row->fingerprint, 0, sizeof row->fingerprint);
}

static bool chan_keys_is_older(const chan_keys_row *row, const channels_key_changed *event) {
    return event->change < row->change && event->at_utc <= row->at_utc;
}

static void chan_keys_store(chan_keys_row *row, const channels_key_changed *event) {
    memset(row, 0, sizeof *row);
    row->at_utc = event->at_utc;
    row->change = event->change;
    row->person = event->person;
    memcpy(row->fingerprint, event->fingerprint, sizeof row->fingerprint);
    row->action = event->action;
    row->is_set = event->is_set;
    row->has_previous = event->has_previous;
}

void chan_keys_book_on_key_changed(void *raw_state, const ev_head *head, const channels_key_changed *event) {
    chan_keys_state *state = raw_state;
    chan_keys_row *row;
    (void)head;
    if (state == NULL || event == NULL) return;
    if (!channels_key_changed_valid(event)) {
        chan_keys_count_unapplied(state);
        return;
    }
    if (posting_keys_rule(event->key) == NULL) return;
    row = &state->rows[event->key - 1u];
    if (event->action == CHANNELS_KEY_MISSING_AT_START) {
        chan_keys_mark_missing(row, event);
        return;
    }
    if (!chan_keys_is_older(row, event)) chan_keys_store(row, event);
}

void chan_keys_book_on_key_page(void *raw_state, const ev_head *head, const channels_key_page *event, ev_bytes tail) {
    chan_keys_state *state = raw_state;
    (void)head;
    if (state == NULL || event == NULL) return;
    if (event->address_bytes != tail.len || !channels_key_page_valid(tail.bytes, tail.len)) {
        chan_keys_count_unapplied(state);
        return;
    }
    memset(state->page, 0, sizeof state->page);
    if (tail.len > 0u) memcpy(state->page, tail.bytes, tail.len);
    state->page_bytes = tail.len;
}

void chan_keys_book_on_store_seen(void *raw_state, const ev_head *head, const channels_store_seen *event) {
    chan_keys_state *state = raw_state;
    (void)head;
    if (state == NULL || event == NULL) return;
    if (!channels_store_seen_valid(event)) {
        chan_keys_count_unapplied(state);
        return;
    }
    state->store = *event;
}

uint8_t chan_keys_store_of(const chan_keys_state *state) {
    return state == NULL ? CHANNELS_STORE_NONE : state->store.state;
}

uint8_t chan_keys_held_of(const chan_keys_state *state, uint32_t number) {
    if (state == NULL || number == 0u || number > CHANNELS_KEYS_MAX) return CHANNELS_STORE_KEY_NOT_KNOWN;
    return state->store.held[number - 1u];
}

const chan_keys_row *chan_keys_row_of(const chan_keys_state *state, uint32_t number) {
    if (state == NULL || number == 0u || number > CHANNELS_KEYS_MAX) return NULL;
    return &state->rows[number - 1u];
}

uint32_t chan_keys_change_of(const chan_keys_state *state, uint32_t number) {
    const chan_keys_row *row = chan_keys_row_of(state, number);
    return row == NULL ? 0u : row->change;
}

core_str_t chan_keys_page_of(const chan_keys_state *state) {
    if (state == NULL || state->page_bytes == 0u || state->page_bytes > CHANNELS_KEY_PAGE_MAX) {
        return (core_str_t){NULL, 0};
    }
    return (core_str_t){.ptr = state->page, .len = state->page_bytes};
}

uint32_t chan_keys_unapplied_count(const chan_keys_state *state) {
    return state == NULL ? 0u : state->unapplied;
}
