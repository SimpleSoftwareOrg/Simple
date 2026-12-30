#include "systems/house/cases/cases_media/src/cases_media_glue.h"
#include "systems/house/cases/cases_media/tests/cases_media_kit.h"

#include <string.h>

#include "lib/sim/testfit/testfit.h"

static _Alignas(8) unsigned char kit_payload[sizeof(cases_media_set) + CASES_MEDIA_HASHES];
static uint64_t kit_seq = 1;

void media_kit_hash(uint8_t hash[CASES_HASH_BYTES], uint8_t seed, uint32_t part) {
    memset(hash, seed, CASES_HASH_BYTES);
    hash[CASES_HASH_BYTES - 1] = testfit_u8(part);
}

static void media_kit_fold_book(cases_media_book *state, const ev_head *head, const unsigned char *payload) {
    if (head->kind == CASES_MEDIA_SET) {
        cases_media_set event;
        uint32_t fixed = sizeof event;
        ev_bytes tail = {.bytes = payload + fixed, .len = head->len - fixed};
        memcpy(&event, payload, sizeof event);
        cases_media_book_on_media_set(state, head, &event, tail);
    } else if (head->kind == CASES_ERASED) {
        cases_erased event;
        uint32_t fixed = sizeof event;
        ev_bytes tail = {.bytes = payload + fixed, .len = head->len - fixed};
        memcpy(&event, payload, sizeof event);
        cases_media_book_on_erased(state, head, &event, tail);
    }
}

static void media_kit_fold_desk_more(cases_media_desk *state, const ev_head *head, const unsigned char *payload) {
    if (head->kind == CASES_MEDIA_SEEN) {
        cases_media_seen event;
        memcpy(&event, payload, sizeof event);
        cases_media_desk_on_media_seen(state, head, &event);
    } else if (head->kind == CASES_UPLOAD_SENT) {
        upload_sent event;
        memcpy(&event, payload, sizeof event);
        cases_media_desk_on_upload_sent(state, head, &event);
    } else if (head->kind == CASES_UPLOAD_REVOKED) {
        upload_revoked event;
        memcpy(&event, payload, sizeof event);
        cases_media_desk_on_upload_revoked(state, head, &event);
    }
}

static void media_kit_fold_desk(cases_media_desk *state, const ev_head *head, const unsigned char *payload) {
    if (head->kind == EV_KIND_STARTED) {
        ev_started event;
        memcpy(&event, payload, sizeof event);
        cases_media_desk_on_started(state, head, &event);
    } else if (head->kind == CASES_UPLOAD_OPENED) {
        cases_upload_opened event;
        memcpy(&event, payload, sizeof event);
        cases_media_desk_on_upload_opened(state, head, &event);
    } else if (head->kind == CASES_MEDIA_SET) {
        cases_media_set event;
        uint32_t fixed = sizeof event;
        ev_bytes tail = {.bytes = payload + fixed, .len = head->len - fixed};
        memcpy(&event, payload, sizeof event);
        cases_media_desk_on_media_set(state, head, &event, tail);
    } else {
        media_kit_fold_desk_more(state, head, payload);
    }
}

void media_kit_fold(cases_media_state *state, uint16_t kind, const void *payload, uint32_t bytes) {
    ev_head head = {.len = bytes, .kind = kind, .seq = kit_seq, .time_us = MEDIA_KIT_TIME_US};
    kit_seq++;
    media_kit_fold_book(&state->book, &head, payload);
    media_kit_fold_desk(&state->desk, &head, payload);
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

uint32_t media_kit_fate(const cases_media_state *state, uint8_t seed, uint32_t part) {
    uint8_t hash[CASES_HASH_BYTES];
    media_kit_hash(hash, seed, part);
    return cases_media_fate(&state->book, hash);
}
