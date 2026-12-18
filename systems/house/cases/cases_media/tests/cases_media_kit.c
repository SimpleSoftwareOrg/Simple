#include "systems/house/cases/cases_media/tests/cases_media_kit.h"

#include <string.h>

static _Alignas(8) unsigned char kit_payload[sizeof(cases_media_set) + CASES_MEDIA_HASHES];
static uint64_t kit_seq = 1;

void media_kit_hash(uint8_t hash[CASES_HASH_BYTES], uint8_t seed, uint32_t part) {
    memset(hash, seed, CASES_HASH_BYTES);
    hash[CASES_HASH_BYTES - 1] = part & UINT8_MAX;
}

void media_kit_fold(cases_media_state *state, uint16_t kind, const void *payload, uint32_t bytes) {
    ev_head head = {.len = bytes, .kind = kind, .seq = kit_seq, .time_us = MEDIA_KIT_TIME_US};
    kit_seq++;
    for (uint16_t index = 0; index < cases_media_module.selector_count; index++) {
        const ev_selector *selector = &cases_media_module.selectors[index];
        void *place = (unsigned char *)state + selector->offset;
        for (uint16_t fold = 0; fold < selector->fold_count; fold++) {
            if (selector->folds[fold].kind == kind) selector->folds[fold].fold(place, &head, payload);
        }
    }
}

void media_kit_store(cases_media_state *state, const media_kit_item *item) {
    cases_media_set event = {.bytes = 5, .media = item->media, .owner = item->owner, .editor = MEDIA_KIT_EDITOR,
                             .owner_kind = item->owner_kind, .scope = CASES_SCOPE_CASE, .type = item->type == 0u ? CASES_TYPE_JPEG : item->type,
                             .parts = item->parts};
    uint32_t bytes = sizeof event;
    memcpy(kit_payload, &event, sizeof event);
    for (uint32_t part = 0; part < item->parts && part < CASES_MEDIA_PARTS; part++) {
        media_kit_hash(kit_payload + bytes, item->seed, part);
        bytes += CASES_HASH_BYTES;
    }
    media_kit_fold(state, CASES_MEDIA_SET, kit_payload, bytes);
}

void media_kit_erase(cases_media_state *state, uint8_t target_kind, uint32_t target) {
    cases_erased event = {.target = target, .editor = MEDIA_KIT_EDITOR, .target_kind = target_kind, .reason_bytes = 1};
    memcpy(kit_payload, &event, sizeof event);
    kit_payload[sizeof event] = 'r';
    media_kit_fold(state, CASES_ERASED, kit_payload, sizeof event + 1u);
}

void media_kit_remove(cases_media_state *state, uint32_t media, uint32_t article) {
    cases_media_removed event = {.media = media, .article = article, .editor = MEDIA_KIT_EDITOR};
    media_kit_fold(state, CASES_MEDIA_REMOVED, &event, sizeof event);
}

uint32_t media_kit_fate(const cases_media_state *state, uint8_t seed, uint32_t part) {
    uint8_t hash[CASES_HASH_BYTES];
    media_kit_hash(hash, seed, part);
    return cases_media_fate(&state->book, hash);
}
