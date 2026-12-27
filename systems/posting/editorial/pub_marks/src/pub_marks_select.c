#include "systems/posting/editorial/pub_marks/src/pub_marks_internal.h"

uint32_t pub_marks_count(const pub_marks_state *state) {
    if (state == NULL) return 0u;
    return state->count > PUB_MARKS_CAP ? PUB_MARKS_CAP : state->count;
}

uint32_t pub_marks_ignored(const pub_marks_state *state) {
    return state == NULL ? 0u : state->ignored;
}

const pub_marks_record *pub_marks_at(const pub_marks_state *state, size_t index) {
    if (state == NULL || index >= (size_t)pub_marks_count(state)) return NULL;
    if (state->records[index].used == 0u || state->records[index].seen_live != 0u) return NULL;
    return &state->records[index];
}

static const pub_marks_record *pub_marks_kept(const pub_marks_state *state, const uint8_t pub_id[EDITORIAL_ID_BYTES],
                                              uint8_t channel) {
    uint32_t slot;
    if (state == NULL || pub_id == NULL) return NULL;
    if (channel == 0u || channel > EDITORIAL_CHANNELS_MAX) return NULL;
    slot = pub_marks_find_slot(state, pub_id, channel);
    if (slot == PUB_MARKS_NO_SLOT || slot >= pub_marks_count(state)) return NULL;
    return &state->records[slot];
}

const pub_marks_record *pub_marks_find(const pub_marks_state *state, const uint8_t pub_id[EDITORIAL_ID_BYTES],
                                       uint8_t channel) {
    const pub_marks_record *record = pub_marks_kept(state, pub_id, channel);
    return record == NULL || record->seen_live != 0u ? NULL : record;
}

const pub_marks_record *pub_marks_seen(const pub_marks_state *state, const uint8_t pub_id[EDITORIAL_ID_BYTES], uint8_t channel) {
    const pub_marks_record *record = pub_marks_kept(state, pub_id, channel);
    return record == NULL || record->seen_live == 0u ? NULL : record;
}

bool pub_marks_gone_utc(const pub_marks_state *state, const uint8_t pub_id[EDITORIAL_ID_BYTES], uint8_t channel,
                        int64_t *out_utc) {
    const pub_marks_record *record = pub_marks_find(state, pub_id, channel);
    if (record == NULL) return false;
    if (out_utc != NULL) *out_utc = record->gone_utc;
    return true;
}

bool pub_marks_service_has_no(const pub_marks_state *state, const uint8_t pub_id[EDITORIAL_ID_BYTES], uint8_t channel) {
    const pub_marks_record *record = pub_marks_find(state, pub_id, channel);
    return record != NULL && record->is_certain != 0;
}
