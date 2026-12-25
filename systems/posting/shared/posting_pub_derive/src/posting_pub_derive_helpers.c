#include <stdbool.h>
#include <stddef.h>
#include <string.h>

#include "systems/posting/shared/posting_pub_derive/posting_pub_derive.h"

void posting_pub_write_fixed(publications_emitted *emitted, uint16_t kind, const void *event, uint32_t len) {
    if (emitted == NULL) return;
    memset(emitted, 0, sizeof *emitted);
    if (len > sizeof emitted->payload) return;
    emitted->kind = kind;
    emitted->len = len;
    memcpy(emitted->payload, event, len);
}

void posting_pub_bump_counter(uint32_t *counter) {
    if (*counter < UINT32_MAX) *counter += 1u;
}

uint8_t posting_pub_flight_actor_map(uint8_t flight_actor) {
    if (flight_actor == POSTING_PUB_DERIVE_FLIGHT_ACTOR_SYSTEM) return POSTING_PUB_DERIVE_PUB_ACTOR_SYSTEM;
    if (flight_actor == POSTING_PUB_DERIVE_FLIGHT_ACTOR_WORKER) return POSTING_PUB_DERIVE_PUB_ACTOR_WORKER;
    return 0;
}

bool publications_unclear(const publications_record *record) {
    if (record->state == POSTING_PUB_DERIVE_UNKNOWN_STATE) return true;
    return record->state == POSTING_PUB_DERIVE_WAITS_PERSON_STATE && record->reason == POSTING_PUB_DERIVE_WAIT_UNKNOWN;
}

bool posting_pub_wait_allowed_in_fold(const publications_record *record, uint8_t reason) {
    if (record->state == POSTING_PUB_DERIVE_DUE_STATE) {
        if (record->mode == POSTING_PUB_DERIVE_MODE_MANUAL) return true;
        return record->mode == POSTING_PUB_DERIVE_MODE_DESK &&
               reason == POSTING_PUB_DERIVE_WAIT_DESK_CONTENT;
    }
    if (record->state == POSTING_PUB_DERIVE_IN_FLIGHT_STATE) {
        return record->mode == POSTING_PUB_DERIVE_MODE_DESK;
    }
    return record->state == POSTING_PUB_DERIVE_FAILED_STATE ||
           record->state == POSTING_PUB_DERIVE_UNKNOWN_STATE;
}

bool posting_pub_is_unsent(const publications_record *record) {
    return record->state == POSTING_PUB_DERIVE_FAILED_STATE && record->mode == POSTING_PUB_DERIVE_MODE_API && record->due_utc != 0 &&
           record->actor == POSTING_PUB_DERIVE_PUB_ACTOR_SYSTEM && record->outcome == POSTING_PUB_DERIVE_NO_CALL;
}

publications_reason posting_pub_check_move_step(const publications_record *record, uint8_t to_state,
                                                uint8_t actor, uint8_t confirmed) {
    publications_transition step = {.from_state = record->state, .to_state = to_state, .actor = actor,
                                    .mode = record->mode, .retryable = record->retryable, .confirmed = confirmed,
                                    .is_change = record->due_utc == 0 ? 1u : 0u,
                                    .is_unsent = posting_pub_is_unsent(record) ? 1u : 0u};
    return publications_check_transition(&step);
}

uint16_t posting_pub_pending_remote_len(const publications_pending *item, uint16_t url_len) {
    uint32_t difference = (uint32_t)item->tail_len - (uint32_t)url_len;
    uint16_t result = 0;
    memcpy(&result, &difference, sizeof result);
    return result;
}

void posting_pub_fill_chan_live(publications_pending *slot, char *room, posting_pub_slice tail, posting_pub_slice url) {
    uint32_t total = tail.len + url.len;
    uint16_t total_bytes = 0;
    uint16_t url_bytes = 0;
    memcpy(&total_bytes, &total, sizeof total_bytes);
    memcpy(&url_bytes, &url.len, sizeof url_bytes);
    slot->tail_len = total_bytes;
    slot->url_bytes = url_bytes;
    slot->confirmed = 0;
    if (tail.len > 0) memcpy(room, tail.bytes, tail.len);
    if (url.len > 0) memcpy(room + tail.len, url.bytes, url.len);
}

core_str_t posting_pub_desk_slice(const char *ptr, uint16_t len, uint16_t max_len) {
    return (ptr == NULL || len == 0u || len > max_len)
               ? (core_str_t){NULL, 0u} : (core_str_t){ptr, len};
}

bool posting_pub_desk_is_bg(const char *lang) {
    return lang[0] == 'b' && lang[1] == 'g';
}
