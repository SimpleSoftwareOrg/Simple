#include <string.h>

#include "systems/posting/editorial/pub_marks/src/pub_marks_internal.h"

static const uint32_t PUB_MARKS_HASH_OFFSET = 2166136261u;
static const uint32_t PUB_MARKS_HASH_PRIME = 16777619u;

static bool pub_marks_zero(const void *bytes, size_t count) {
    const unsigned char *place = bytes;
    for (size_t index = 0; index < count; index++) {
        if (place[index] != 0u) return false;
    }
    return true;
}

static uint32_t pub_marks_hash_key(const uint8_t pub_id[EDITORIAL_ID_BYTES], uint8_t channel) {
    uint32_t hash = PUB_MARKS_HASH_OFFSET;
    for (size_t index = 0; index < EDITORIAL_ID_BYTES; index++) {
        hash = (hash ^ pub_id[index]) * PUB_MARKS_HASH_PRIME;
    }
    hash = (hash ^ channel) * PUB_MARKS_HASH_PRIME;
    return hash & (PUB_MARKS_INDEX_SLOTS - 1u);
}

static bool pub_marks_record_matches(const pub_marks_record *record, const uint8_t pub_id[EDITORIAL_ID_BYTES],
                                     uint8_t channel) {
    if (record->used == 0u || record->channel != channel) return false;
    return memcmp(record->pub_id, pub_id, EDITORIAL_ID_BYTES) == 0;
}

uint32_t pub_marks_find_slot(const pub_marks_state *state, const uint8_t pub_id[EDITORIAL_ID_BYTES],
                             uint8_t channel) {
    uint32_t start;
    if (state == NULL || pub_id == NULL) return PUB_MARKS_NO_SLOT;
    start = pub_marks_hash_key(pub_id, channel);
    for (uint32_t step = 0; step < PUB_MARKS_INDEX_SLOTS; step++) {
        uint32_t probe = (start + step) & (PUB_MARKS_INDEX_SLOTS - 1u);
        uint16_t entry = state->index[probe];
        uint32_t slot;
        if (entry == 0u) return PUB_MARKS_NO_SLOT;
        slot = (uint32_t)entry - 1u;
        if (slot < PUB_MARKS_CAP &&
            pub_marks_record_matches(&state->records[slot], pub_id, channel)) {
            return slot;
        }
    }
    return PUB_MARKS_NO_SLOT;
}

static bool pub_marks_index_insert(pub_marks_state *state, const uint8_t pub_id[EDITORIAL_ID_BYTES],
                                   uint8_t channel, uint32_t slot) {
    uint32_t start = pub_marks_hash_key(pub_id, channel);
    uint32_t value = slot + 1u;
    uint16_t entry = 0u;
    if (slot >= PUB_MARKS_CAP) return false;
    memcpy(&entry, &value, sizeof entry);
    for (uint32_t step = 0; step < PUB_MARKS_INDEX_SLOTS; step++) {
        uint32_t probe = (start + step) & (PUB_MARKS_INDEX_SLOTS - 1u);
        if (state->index[probe] == 0u) {
            state->index[probe] = entry;
            return true;
        }
    }
    return false;
}

static bool pub_marks_fields_valid(const ev_head *head, const channels_gone *event) {
    if (head == NULL || event == NULL || head->kind != CHANNELS_GONE) return false;
    if (head->len != CHANNELS_GONE_BYTES) return false;
    if (event->channel == 0u || event->channel > EDITORIAL_CHANNELS_MAX) return false;
    if (event->absent_count == 0u || event->absent_count > CHANNELS_CHECKS_MAX) return false;
    if (!pub_marks_zero(event->reserved, sizeof event->reserved)) return false;
    return !pub_marks_zero(event->pub_id, EDITORIAL_ID_BYTES);
}

static void pub_marks_note_ignored(pub_marks_state *state) {
    if (state->ignored < UINT32_MAX) state->ignored += 1u;
}

static void pub_marks_add_record(pub_marks_state *state, const channels_gone *event) {
    uint32_t next = state->count;
    pub_marks_record *record;
    if (pub_marks_find_slot(state, event->pub_id, event->channel) != PUB_MARKS_NO_SLOT) return;
    if (next >= PUB_MARKS_CAP) {
        pub_marks_note_ignored(state);
        return;
    }
    record = &state->records[next];
    *record = (pub_marks_record){.gone_utc = event->gone_utc, .channel = event->channel, .used = 1u};
    record->is_certain = event->absent_count >= CHANNELS_GONE_CERTAIN_CHECKS ? 1u : 0u;
    memcpy(record->pub_id, event->pub_id, EDITORIAL_ID_BYTES);
    if (!pub_marks_index_insert(state, event->pub_id, event->channel, next)) {
        memset(record, 0, sizeof *record);
        pub_marks_note_ignored(state);
        return;
    }
    state->count = next + 1u;
}

void pub_marks_book_on_gone(pub_marks_state *state, const ev_head *head, const channels_gone *event) {
    if (state == NULL) return;
    if (!pub_marks_fields_valid(head, event)) {
        pub_marks_note_ignored(state);
        return;
    }
    pub_marks_add_record(state, event);
}

void pub_marks_init(pub_marks_state *state) {
    if (state == NULL) return;
    memset(state, 0, sizeof *state);
}

bool pub_marks_fold(pub_marks_state *state, const ev_head *head, const void *payload) {
    channels_gone event;
    uint32_t before;
    if (state == NULL || head == NULL || payload == NULL) return false;
    if (head->kind != CHANNELS_GONE || head->len != CHANNELS_GONE_BYTES) {
        pub_marks_note_ignored(state);
        return false;
    }
    before = state->ignored;
    memcpy(&event, payload, sizeof event);
    pub_marks_book_on_gone(state, head, &event);
    return state->ignored == before;
}
