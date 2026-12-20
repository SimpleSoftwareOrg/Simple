#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>
#include <string.h>

#include "systems/posting/assist/manual/src/manual_internal.h"

uint32_t manual_safe_open_count(const manual_state *state) {
    uint32_t count = 0;
    if (state == NULL) return 0;
    for (uint32_t slot = 0; slot < MANUAL_OPEN_CAP; slot++) {
        if (state->open_packs[slot].state == MANUAL_PACK_OPEN) count += 1;
    }
    return count;
}

uint32_t manual_find_free_open_slot(const manual_state *state) {
    if (state == NULL) return MANUAL_NO_SLOT;
    for (uint32_t slot = 0; slot < MANUAL_OPEN_CAP; slot++) {
        if (state->open_packs[slot].state == MANUAL_PACK_EMPTY) return slot;
    }
    return MANUAL_NO_SLOT;
}

uint32_t manual_find_open_by_pub(const manual_state *state, const uint8_t pub_id[ASSIST_ID_BYTES]) {
    if (state == NULL || pub_id == NULL) return MANUAL_NO_SLOT;
    for (uint32_t slot = 0; slot < MANUAL_OPEN_CAP; slot++) {
        if (state->open_packs[slot].state != MANUAL_PACK_OPEN) continue;
        if (memcmp(state->open_packs[slot].pub_id, pub_id, ASSIST_ID_BYTES) == 0) return slot;
    }
    return MANUAL_NO_SLOT;
}

uint32_t manual_find_history_by_pub(const manual_state *state, const uint8_t pub_id[ASSIST_ID_BYTES]) {
    uint32_t limit;
    if (state == NULL || pub_id == NULL) return MANUAL_NO_SLOT;
    limit = state->history_count > MANUAL_HISTORY_CAP ? MANUAL_HISTORY_CAP : state->history_count;
    for (uint32_t slot = 0; slot < limit; slot++) {
        uint8_t status = state->history[slot].state;
        if (status != MANUAL_PACK_LINKED && status != MANUAL_PACK_CLOSED) continue;
        if (memcmp(state->history[slot].pub_id, pub_id, ASSIST_ID_BYTES) == 0) return slot;
    }
    return MANUAL_NO_SLOT;
}

static bool pack_older(const manual_open_pack *left, const manual_open_pack *right) {
    if (left->due_utc != right->due_utc) return left->due_utc < right->due_utc;
    if (left->opened_seq != right->opened_seq) return left->opened_seq < right->opened_seq;
    return memcmp(left->pub_id, right->pub_id, ASSIST_ID_BYTES) < 0;
}

static void sort_slots(const manual_state *state, uint32_t slots[MANUAL_OPEN_CAP], size_t count) {
    for (size_t outer = 0; outer < count; outer++) {
        for (size_t inner = outer + 1; inner < count; inner++) {
            if (!pack_older(&state->open_packs[slots[inner]], &state->open_packs[slots[outer]])) continue;
            uint32_t swap = slots[outer];
            slots[outer] = slots[inner];
            slots[inner] = swap;
        }
    }
}

static void fill_summary(const manual_open_pack *pack, manual_pack_summary *summary) {
    memset(summary, 0, sizeof *summary);
    memcpy(summary->pub_id, pack->pub_id, ASSIST_ID_BYTES);
    memcpy(summary->post_id, pack->post_id, ASSIST_ID_BYTES);
    summary->due_utc = pack->due_utc;
    summary->opened_seq = pack->opened_seq;
    summary->revision = pack->revision;
    summary->attempt = pack->attempt;
    summary->state = pack->state;
    summary->channel = pack->channel;
    summary->alerted = pack->alerted;
    memcpy(summary->approval_hash, pack->approval_hash, ASSIST_HASH_BYTES);
}

uint32_t manual_open_count(const manual_state *state) {
    return manual_safe_open_count(state);
}

static size_t collect_open_slots(const manual_state *state, uint32_t slots[MANUAL_OPEN_CAP]) {
    size_t count = 0;
    for (uint32_t slot = 0; slot < MANUAL_OPEN_CAP; slot++) {
        if (state->open_packs[slot].state != MANUAL_PACK_OPEN) continue;
        slots[count] = slot;
        count += 1;
    }
    sort_slots(state, slots, count);
    return count;
}

size_t manual_open_list(const manual_state *state, manual_summary_page *page) {
    uint32_t slots[MANUAL_OPEN_CAP];
    size_t count;
    size_t copied = 0;
    if (page == NULL) return 0;
    page->total = 0;
    if (state == NULL) return 0;
    count = collect_open_slots(state, slots);
    page->total = count;
    while (copied < count && page->items != NULL && copied < page->cap) {
        fill_summary(&state->open_packs[slots[copied]], &page->items[copied]);
        copied += 1;
    }
    return copied;
}

bool manual_pack_of(const manual_state *state, const uint8_t pub_id[ASSIST_ID_BYTES], manual_pack_summary *summary) {
    uint32_t slot;
    if (state == NULL || pub_id == NULL || summary == NULL) return false;
    slot = manual_find_open_by_pub(state, pub_id);
    if (slot == MANUAL_NO_SLOT) return false;
    fill_summary(&state->open_packs[slot], summary);
    return true;
}

uint32_t manual_waiting_for_channel(const manual_state *state, uint8_t channel) {
    uint32_t count = 0;
    if (state == NULL || channel == 0 || channel > ASSIST_CHANNELS_MAX) return 0;
    for (uint32_t slot = 0; slot < MANUAL_OPEN_CAP; slot++) {
        if (state->open_packs[slot].state != MANUAL_PACK_OPEN) continue;
        if (state->open_packs[slot].channel == channel) count += 1;
    }
    return count;
}

static void fill_history_view(const manual_history_record *record, manual_history_view *out_view) {
    uint16_t url_bytes = record->url_bytes > ASSIST_URL_MAX ? ASSIST_URL_MAX : record->url_bytes;
    memset(out_view, 0, sizeof *out_view);
    memcpy(out_view->pub_id, record->pub_id, ASSIST_ID_BYTES);
    out_view->closed_utc = record->closed_utc;
    out_view->person = record->person;
    out_view->url_bytes = url_bytes;
    out_view->channel = record->channel;
    out_view->state = record->state;
    out_view->close_reason = record->close_reason;
    out_view->alerted = record->alerted;
    if (url_bytes > 0) memcpy(out_view->url, record->url, url_bytes);
}

bool manual_history_of(const manual_state *state, const uint8_t pub_id[ASSIST_ID_BYTES],
                       manual_history_view *out_view) {
    uint32_t slot;
    if (state == NULL || pub_id == NULL || out_view == NULL) return false;
    slot = manual_find_history_by_pub(state, pub_id);
    if (slot == MANUAL_NO_SLOT) return false;
    fill_history_view(&state->history[slot], out_view);
    return true;
}
