#include <stddef.h>
#include <stdint.h>
#include <string.h>

#include "systems/posting/editorial/posts_book/src/posts_book_internal.h"

void posts_init(posts_state *state) {
    if (state == NULL) return;
    memset(state, 0, sizeof *state);
}

static uint64_t posts_book_prefix_of(const uint8_t ident[EDITORIAL_ID_BYTES]) {
    uint64_t prefix = 0;
    memcpy(&prefix, ident, sizeof prefix);
    return prefix;
}

posts_slot posts_find_slot(const posts_state *state, const uint8_t post_id[EDITORIAL_ID_BYTES]) {
    posts_slot result = {0, false};
    uint64_t wanted;
    if (state == NULL || post_id == NULL) return result;
    wanted = posts_book_prefix_of(post_id);
    for (size_t index = 0; index < POSTS_CAP; index++) {
        const posts_entry *entry = &state->entries[index];
        if (posts_book_prefix_of(entry->post_id) != wanted) continue;
        if (!posts_valid_state(entry->state)) continue;
        if (memcmp(entry->post_id, post_id, EDITORIAL_ID_BYTES) == 0) {
            result.index = index;
            result.found = true;
            return result;
        }
    }
    return result;
}

posts_slot posts_find_free(const posts_state *state) {
    posts_slot result = {0, false};
    if (state == NULL) return result;
    for (size_t index = 0; index < POSTS_CAP; index++) {
        if (state->entries[index].state == 0) {
            result.index = index;
            result.found = true;
            return result;
        }
    }
    return result;
}

const posts_entry *posts_find(const posts_state *state, const uint8_t post_id[EDITORIAL_ID_BYTES]) {
    posts_slot slot = posts_find_slot(state, post_id);
    return slot.found ? &state->entries[slot.index] : NULL;
}

core_str_t posts_text_of(const posts_state *state, const uint8_t post_id[EDITORIAL_ID_BYTES]) {
    core_str_t empty = {NULL, 0};
    posts_slot slot = posts_find_slot(state, post_id);
    if (!slot.found) return empty;
    if (state->entries[slot.index].text_bytes > EDITORIAL_TEXT_MAX) return empty;
    return (core_str_t){state->texts[slot.index], state->entries[slot.index].text_bytes};
}

core_str_t posts_note_of(const posts_state *state, const uint8_t post_id[EDITORIAL_ID_BYTES]) {
    core_str_t empty = {NULL, 0};
    posts_slot slot = posts_find_slot(state, post_id);
    if (!slot.found) return empty;
    if (state->entries[slot.index].note_bytes > EDITORIAL_NOTE_MAX) return empty;
    return (core_str_t){state->notes[slot.index], state->entries[slot.index].note_bytes};
}

posts_wish posts_wish_beside(const posts_entry *entry, uint32_t online_revision) {
    if (entry == NULL || entry->wanted_revision == 0) return POSTS_WISH_NONE;
    return entry->wanted_revision > online_revision ? POSTS_WISH_NEWER : POSTS_WISH_SAME;
}

size_t posts_for_event(const posts_state *state, const uint8_t event_id[EDITORIAL_ID_BYTES], const posts_entry **out,
                       size_t cap) {
    size_t matched = 0;
    if (state == NULL || event_id == NULL) return 0;
    for (size_t index = 0; index < POSTS_CAP; index++) {
        if (!posts_valid_state(state->entries[index].state)) continue;
        if (memcmp(state->entries[index].event_id, event_id, EDITORIAL_ID_BYTES) != 0) continue;
        if (out != NULL && matched < cap) out[matched] = &state->entries[index];
        matched++;
    }
    return matched;
}

bool posts_before_entry(const posts_entry *left, size_t left_slot, const posts_entry *right, size_t right_slot) {
    if (left->created_us != right->created_us) return left->created_us < right->created_us;
    if (left->created_seq != right->created_seq) return left->created_seq < right->created_seq;
    return left_slot < right_slot;
}

bool posts_after_cursor(const posts_entry *entry, size_t slot, const posts_cursor *cursor) {
    if (!cursor->active) return true;
    if (entry->created_us != cursor->created_us) return entry->created_us > cursor->created_us;
    if (entry->created_seq != cursor->created_seq) return entry->created_seq > cursor->created_seq;
    return slot > cursor->slot;
}

static bool is_waiting(uint8_t state) {
    return state == EDITORIAL_POST_DRAFT || state == EDITORIAL_POST_STALE_STATE;
}

static bool is_ready(uint8_t state) {
    return state == EDITORIAL_POST_APPROVED_STATE || state == EDITORIAL_POST_SCHEDULED_STATE;
}

static size_t count_matching(const posts_state *state, bool waiting) {
    size_t matched = 0;
    for (size_t index = 0; index < POSTS_CAP; index++) {
        uint8_t status = state->entries[index].state;
        if (waiting ? is_waiting(status) : is_ready(status)) matched++;
    }
    return matched;
}

static posts_slot next_matching(const posts_state *state, const posts_cursor *cursor, bool waiting) {
    posts_slot best = {0, false};
    for (size_t index = 0; index < POSTS_CAP; index++) {
        const posts_entry *entry = &state->entries[index];
        bool ok_state = waiting ? is_waiting(entry->state) : is_ready(entry->state);
        if (!ok_state || !posts_after_cursor(entry, index, cursor)) continue;
        if (!best.found || posts_before_entry(entry, index, &state->entries[best.index], best.index)) {
            best.index = index;
            best.found = true;
        }
    }
    return best;
}

static size_t select_page(const posts_state *state, const posts_page *page, size_t *total, bool waiting) {
    posts_cursor cursor = {0, 0, 0, false};
    size_t count = count_matching(state, waiting);
    size_t written = 0;
    size_t target;
    if (total != NULL) *total = count;
    if (page == NULL || page->items == NULL || page->limit == 0 || page->offset >= count) return 0;
    target = page->limit < count - page->offset ? page->limit : count - page->offset;
    for (size_t step = 0; step < page->offset + target; step++) {
        posts_slot next = next_matching(state, &cursor, waiting);
        if (!next.found) break;
        if (step >= page->offset) {
            page->items[written] = &state->entries[next.index];
            written += 1;
        }
        cursor = (posts_cursor){state->entries[next.index].created_us, state->entries[next.index].created_seq,
                                next.index, true};
    }
    return written;
}

size_t posts_waiting_approval(const posts_state *state, const posts_page *page, size_t *total) {
    if (total != NULL) *total = 0;
    if (state == NULL) return 0;
    return select_page(state, page, total, true);
}

size_t posts_approved_or_scheduled(const posts_state *state, const posts_page *page, size_t *total) {
    if (total != NULL) *total = 0;
    if (state == NULL) return 0;
    return select_page(state, page, total, false);
}

static uint8_t entry_content_problem(const posts_state *state, size_t slot) {
    const posts_entry *entry = &state->entries[slot];
    uint8_t computed[EDITORIAL_HASH_BYTES];
    if (entry->channel < 1 || entry->channel > EDITORIAL_CHANNELS_MAX) return EDITORIAL_REJECTED_BAD_CHANNEL;
    if (entry->text_bytes > EDITORIAL_TEXT_MAX) return EDITORIAL_REJECTED_TOO_LONG;
    if (entry->image_count > EDITORIAL_IMAGES_MAX) return EDITORIAL_REJECTED_TOO_MANY_IMAGES;
    if (!posts_entry_hash(state, slot, computed)) return EDITORIAL_REJECTED_BAD_RULE;
    if (memcmp(computed, entry->content_hash, EDITORIAL_HASH_BYTES) != 0) return EDITORIAL_REJECTED_BAD_RULE;
    return POSTS_NO_REASON;
}

uint8_t posts_why_not_approvable_for(const posts_state *state, const uint8_t post_id[EDITORIAL_ID_BYTES],
                                     const posts_cut_check *check) {
    posts_slot slot = posts_find_slot(state, post_id);
    if (!slot.found || state->entries[slot.index].state != EDITORIAL_POST_DRAFT) {
        return EDITORIAL_REJECTED_BAD_TRANSITION;
    }
    if (check != NULL && posts_cut_blocks_entry(&state->entries[slot.index], check)) {
        return EDITORIAL_REJECTED_CUT_FIELD;
    }
    return entry_content_problem(state, slot.index);
}

uint8_t posts_why_not_approvable(const posts_state *state, const uint8_t post_id[EDITORIAL_ID_BYTES], uint16_t cut_mask) {
    posts_cut_check check = {.cut_mask = cut_mask};
    return posts_why_not_approvable_for(state, post_id, &check);
}
