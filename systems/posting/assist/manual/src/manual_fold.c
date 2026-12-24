#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>
#include <string.h>

#include "systems/posting/assist/manual/src/manual_internal.h"

static void mark_unapplied(manual_state *state) {
    if (state->unapplied < UINT32_MAX) state->unapplied += 1;
}

static uint32_t next_history_slot(manual_state *state, const uint8_t pub_id[ASSIST_ID_BYTES]) {
    uint32_t existing = manual_find_history_by_pub(state, pub_id);
    uint32_t slot;
    if (existing != MANUAL_NO_SLOT) return existing;
    if (state->history_count < MANUAL_HISTORY_CAP) {
        slot = state->history_count;
        state->history_count += 1;
        return slot;
    }
    slot = state->history_head % MANUAL_HISTORY_CAP;
    state->history_head = (slot + 1u) % MANUAL_HISTORY_CAP;
    return slot;
}

static void close_open_slot(manual_state *state, uint32_t slot) {
    memset(&state->open_packs[slot], 0, sizeof state->open_packs[slot]);
    if (state->open_count > 0) state->open_count -= 1;
}

static bool opened_event_valid(const assist_manual_opened *event) {
    if (event->channel == 0 || event->channel > ASSIST_CHANNELS_MAX) return false;
    if (event->revision == 0 || event->attempt > ASSIST_ATTEMPTS_MAX || event->reserved != 0) return false;
    if (manual_all_zero(event->pub_id, ASSIST_ID_BYTES) || manual_all_zero(event->post_id, ASSIST_ID_BYTES)) {
        return false;
    }
    return !manual_all_zero(event->approval_hash, ASSIST_HASH_BYTES);
}

static void store_open_pack(manual_state *state, uint32_t slot, const assist_manual_opened *event) {
    manual_open_pack *pack = &state->open_packs[slot];
    memset(pack, 0, sizeof *pack);
    memcpy(pack->pub_id, event->pub_id, ASSIST_ID_BYTES);
    memcpy(pack->post_id, event->post_id, ASSIST_ID_BYTES);
    pack->due_utc = event->due_utc;
    state->open_order += 1;
    pack->opened_seq = state->open_order;
    pack->revision = event->revision;
    pack->attempt = event->attempt;
    pack->state = MANUAL_PACK_OPEN;
    pack->channel = event->channel;
    pack->alerted = 0;
    memcpy(pack->approval_hash, event->approval_hash, ASSIST_HASH_BYTES);
    state->open_count += 1;
}

static void clear_pending_pub(manual_state *state, const uint8_t pub_id[ASSIST_ID_BYTES]) {
    for (uint32_t idx = 0; idx < MANUAL_PENDING_CAP; idx++) {
        if (state->pending_used[idx] != 0 && memcmp(state->pending_due[idx].pub_id, pub_id, ASSIST_ID_BYTES) == 0) {
            state->pending_used[idx] = 0;
            state->pending_withdrawn_by[idx] = 0;
            memset(&state->pending_due[idx], 0, sizeof state->pending_due[idx]);
            if (state->pending_count > 0) state->pending_count -= 1u;
        }
    }
}

static bool has_pending_pub(const manual_state *state, const uint8_t pub_id[ASSIST_ID_BYTES]) {
    for (uint32_t idx = 0; idx < MANUAL_PENDING_CAP; idx++) {
        if (state->pending_used[idx] != 0 && memcmp(state->pending_due[idx].pub_id, pub_id, ASSIST_ID_BYTES) == 0) {
            return true;
        }
    }
    return false;
}

static bool queue_pending_due(manual_state *state, const editorial_pub_due *event) {
    for (uint32_t idx = 0; idx < MANUAL_PENDING_CAP; idx++) {
        if (state->pending_used[idx] == 0) {
            state->pending_due[idx] = *event;
            state->pending_used[idx] = 1u;
            state->pending_count += 1u;
            return true;
        }
    }
    return false;
}

void manual_manual_on_pub_due(void *raw_state, const ev_head *head, const editorial_pub_due *event) {
    manual_state *state = raw_state;
    (void)head;
    if (state == NULL || event == NULL || event->mode != EDITORIAL_MODE_MANUAL) return;
    if (manual_find_open_by_pub(state, event->pub_id) != MANUAL_NO_SLOT ||
        manual_find_history_by_pub(state, event->pub_id) != MANUAL_NO_SLOT) {
        return;
    }
    if (has_pending_pub(state, event->pub_id)) return;
    if (!queue_pending_due(state, event)) mark_unapplied(state);
}

static void clear_first_pending(manual_state *state) {
    for (uint32_t idx = 0; idx < MANUAL_PENDING_CAP; idx++) {
        if (state->pending_used[idx] != 0) {
            state->pending_used[idx] = 0;
            state->pending_withdrawn_by[idx] = 0;
            memset(&state->pending_due[idx], 0, sizeof state->pending_due[idx]);
            if (state->pending_count > 0) state->pending_count -= 1u;
            return;
        }
    }
}

void manual_manual_on_clock_tick(void *raw_state, const ev_head *head, const clock_tick *event) {
    manual_state *state = raw_state;
    (void)head;
    (void)event;
    if (state == NULL) return;
    state->wake_s = 0;
    clear_first_pending(state);
}

void manual_manual_on_clock_wake(void *raw_state, const ev_head *head, const clock_wake *event) {
    manual_state *state = raw_state;
    (void)head;
    if (state != NULL && event != NULL) state->wake_s = clockwake_fold(state->wake_s, event);
}

void manual_manual_on_opened(void *raw_state, const ev_head *head, const assist_manual_opened *event) {
    manual_state *state = raw_state;
    uint32_t slot;
    (void)head;
    if (state == NULL || event == NULL || !opened_event_valid(event)) {
        if (state != NULL) mark_unapplied(state);
        return;
    }
    clear_pending_pub(state, event->pub_id);
    if (manual_find_open_by_pub(state, event->pub_id) != MANUAL_NO_SLOT ||
        manual_find_history_by_pub(state, event->pub_id) != MANUAL_NO_SLOT) {
        return;
    }
    slot = manual_find_free_open_slot(state);
    if (slot == MANUAL_NO_SLOT || manual_safe_open_count(state) >= MANUAL_OPEN_CAP) {
        mark_unapplied(state);
        return;
    }
    store_open_pack(state, slot, event);
}

static bool alerted_event_valid(const assist_manual_alerted *event) {
    if (event->channel == 0 || event->channel > ASSIST_CHANNELS_MAX || event->revision == 0) return false;
    if (manual_all_zero(event->pub_id, ASSIST_ID_BYTES)) return false;
    return manual_all_zero(event->reserved, sizeof event->reserved);
}

void manual_manual_on_alerted(void *raw_state, const ev_head *head, const assist_manual_alerted *event) {
    manual_state *state = raw_state;
    uint32_t slot;
    (void)head;
    if (state == NULL || event == NULL || !alerted_event_valid(event)) {
        if (state != NULL) mark_unapplied(state);
        return;
    }
    slot = manual_find_open_by_pub(state, event->pub_id);
    if (slot == MANUAL_NO_SLOT) {
        if (manual_find_history_by_pub(state, event->pub_id) == MANUAL_NO_SLOT) mark_unapplied(state);
        return;
    }
    if (state->open_packs[slot].channel != event->channel || state->open_packs[slot].revision != event->revision) {
        mark_unapplied(state);
        return;
    }
    state->open_packs[slot].alerted = 1;
}

void manual_manual_on_audited(void *raw_state, const ev_head *head, const assist_manual_audited *event) {
    manual_state *state = raw_state;
    uint32_t slot;
    (void)head;
    if (event->action != ASSIST_MANUAL_ACTION_PACK || event->outcome != ASSIST_AUDIT_ALLOWED) return;
    slot = manual_find_open_by_pub(state, event->pub_id);
    if (slot != MANUAL_NO_SLOT) state->open_packs[slot].shown = 1;
}

void manual_manual_on_post_withdrawn(void *raw_state, const ev_head *head, const editorial_post_withdrawn *event) {
    manual_state *state = raw_state;
    (void)head;
    for (uint32_t slot = 0; slot < MANUAL_OPEN_CAP; slot++) {
        manual_open_pack *pack = &state->open_packs[slot];
        if (pack->state == MANUAL_PACK_OPEN && memcmp(pack->post_id, event->post_id, ASSIST_ID_BYTES) == 0) pack->withdrawn_by = event->person;
    }
    for (uint32_t idx = 0; idx < MANUAL_PENDING_CAP; idx++) {
        if (state->pending_used[idx] == 0 || memcmp(state->pending_due[idx].post_id, event->post_id, ASSIST_ID_BYTES) != 0) continue;
        state->pending_withdrawn_by[idx] = event->person;
    }
}

static bool link_event_valid(const assist_manual_link_recorded *event, ev_bytes tail) {
    if (event->channel == 0 || event->channel > ASSIST_CHANNELS_MAX || event->person == 0) return false;
    if (event->reserved != 0 || manual_all_zero(event->pub_id, ASSIST_ID_BYTES)) return false;
    if (event->url_bytes == 0 || event->url_bytes > ASSIST_URL_MAX) return false;
    if (tail.len != event->url_bytes || tail.bytes == NULL) return false;
    return manual_url_valid((const char *)tail.bytes, event->url_bytes);
}

static void store_link_history(manual_state *state, uint32_t open_slot,
                               const assist_manual_link_recorded *event, ev_bytes tail) {
    uint32_t hist_slot = next_history_slot(state, event->pub_id);
    manual_history_record *record = &state->history[hist_slot];
    memset(record, 0, sizeof *record);
    memcpy(record->pub_id, event->pub_id, ASSIST_ID_BYTES);
    record->closed_utc = event->recorded_utc;
    record->person = event->person;
    record->url_bytes = event->url_bytes;
    record->channel = event->channel;
    record->state = MANUAL_PACK_LINKED;
    record->alerted = state->open_packs[open_slot].alerted;
    memcpy(record->url, tail.bytes, event->url_bytes);
    close_open_slot(state, open_slot);
}

static void handle_missing_open_history(manual_state *state, const uint8_t pub_id[ASSIST_ID_BYTES],
                                        uint8_t wanted_state) {
    uint32_t hist_slot = manual_find_history_by_pub(state, pub_id);
    if (hist_slot == MANUAL_NO_SLOT || state->history[hist_slot].state != wanted_state) {
        mark_unapplied(state);
    }
}

void manual_manual_on_link_recorded(void *raw_state, const ev_head *head,
                                    const assist_manual_link_recorded *event, ev_bytes tail) {
    manual_state *state = raw_state;
    uint32_t open_slot;
    (void)head;
    if (state == NULL || event == NULL || !link_event_valid(event, tail)) {
        if (state != NULL) mark_unapplied(state);
        return;
    }
    open_slot = manual_find_open_by_pub(state, event->pub_id);
    if (open_slot == MANUAL_NO_SLOT) {
        handle_missing_open_history(state, event->pub_id, MANUAL_PACK_LINKED);
        return;
    }
    if (state->open_packs[open_slot].channel != event->channel) {
        mark_unapplied(state);
        return;
    }
    store_link_history(state, open_slot, event, tail);
}

static bool closed_event_valid(const assist_manual_closed *event) {
    if (event->channel == 0 || event->channel > ASSIST_CHANNELS_MAX || event->person == 0) return false;
    if (event->reason < ASSIST_MANUAL_CLOSE_CANCELLED || event->reason > ASSIST_MANUAL_CLOSE_OTHER) return false;
    if (manual_all_zero(event->pub_id, ASSIST_ID_BYTES)) return false;
    return manual_all_zero(event->reserved, sizeof event->reserved);
}

static void store_close_history(manual_state *state, uint32_t open_slot, const assist_manual_closed *event) {
    uint32_t hist_slot = next_history_slot(state, event->pub_id);
    manual_history_record *record = &state->history[hist_slot];
    memset(record, 0, sizeof *record);
    memcpy(record->pub_id, event->pub_id, ASSIST_ID_BYTES);
    record->closed_utc = event->closed_utc;
    record->person = event->person;
    record->channel = event->channel;
    record->state = MANUAL_PACK_CLOSED;
    record->close_reason = event->reason;
    record->alerted = state->open_packs[open_slot].alerted;
    close_open_slot(state, open_slot);
}

void manual_manual_on_closed(void *raw_state, const ev_head *head, const assist_manual_closed *event) {
    manual_state *state = raw_state;
    uint32_t open_slot;
    (void)head;
    if (state == NULL || event == NULL || !closed_event_valid(event)) {
        if (state != NULL) mark_unapplied(state);
        return;
    }
    open_slot = manual_find_open_by_pub(state, event->pub_id);
    if (open_slot == MANUAL_NO_SLOT) {
        handle_missing_open_history(state, event->pub_id, MANUAL_PACK_CLOSED);
        return;
    }
    if (state->open_packs[open_slot].channel != event->channel) {
        mark_unapplied(state);
        return;
    }
    store_close_history(state, open_slot, event);
}

static bool fold_with_tail(manual_state *state, const ev_head *head, const unsigned char *bytes) {
    assist_manual_link_recorded event;
    uint32_t fixed = sizeof event;
    ev_bytes tail;
    if (head->len < fixed || head->len > fixed + ASSIST_URL_MAX) {
        mark_unapplied(state);
        return false;
    }
    memcpy(&event, bytes, fixed);
    tail.bytes = bytes + fixed;
    tail.len = head->len - fixed;
    manual_manual_on_link_recorded(state, head, &event, tail);
    return true;
}

static bool fold_fixed_other(manual_state *state, const ev_head *head, const unsigned char *bytes) {
    if (head->kind == ASSIST_MANUAL_CLOSED && head->len == sizeof(assist_manual_closed)) {
        assist_manual_closed event;
        memcpy(&event, bytes, sizeof event);
        manual_manual_on_closed(state, head, &event);
        return true;
    }
    if (head->kind == ASSIST_MANUAL_ALERTED && head->len == sizeof(assist_manual_alerted)) {
        assist_manual_alerted event;
        memcpy(&event, bytes, sizeof event);
        manual_manual_on_alerted(state, head, &event);
        return true;
    }
    mark_unapplied(state);
    return false;
}

static bool fold_fixed(manual_state *state, const ev_head *head, const unsigned char *bytes) {
    if (head->kind == ASSIST_MANUAL_OPENED && head->len == sizeof(assist_manual_opened)) {
        assist_manual_opened event;
        memcpy(&event, bytes, sizeof event);
        manual_manual_on_opened(state, head, &event);
        return true;
    }
    return fold_fixed_other(state, head, bytes);
}

bool manual_fold(manual_state *state, const ev_head *head, const void *payload) {
    const unsigned char *bytes = payload;
    if (state == NULL || head == NULL || (head->len > 0 && bytes == NULL)) return false;
    if (head->kind == ASSIST_MANUAL_LINK_RECORDED) return fold_with_tail(state, head, bytes);
    return fold_fixed(state, head, bytes);
}
