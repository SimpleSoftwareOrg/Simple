#include <stdbool.h>
#include <stdint.h>
#include <string.h>

#include "systems/house/cases/cases_keep/src/cases_keep_glue.h"

static void dropped(cases_text *state) {
    if (state->dropped < UINT32_MAX) state->dropped++;
}

static uint32_t entry_count(const cases_text *state) {
    return state->count < CASES_KEEP_CASES ? state->count : CASES_KEEP_CASES;
}

static cases_text_entry *entry_of(cases_text *state, uint32_t case_id) {
    uint32_t count = entry_count(state);
    for (uint32_t index = 0; index < count; index++) {
        if (state->entries[index].case_id == case_id) return &state->entries[index];
    }
    return NULL;
}

static uint32_t entry_bytes(const cases_text_entry *entry) {
    return (uint32_t)entry->title_bytes + entry->description_bytes;
}

static void shift_after(cases_text *state, uint32_t end, uint32_t bytes) {
    uint32_t count = entry_count(state);
    for (uint32_t index = 0; index < count; index++) {
        cases_text_entry *other = &state->entries[index];
        if (entry_bytes(other) > 0u && other->start >= end) other->start -= bytes;
    }
}

static void cut(cases_text *state, cases_text_entry *entry) {
    uint32_t end = 0;
    uint32_t bytes = entry_bytes(entry);
    entry->title_bytes = 0;
    entry->description_bytes = 0;
    if (bytes == 0u || state->used > CASES_KEEP_POOL_BYTES || entry->start > state->used || bytes > state->used - entry->start) return;
    end = entry->start + bytes;
    memmove(state->pool + entry->start, state->pool + end, state->used - end);
    shift_after(state, end, bytes);
    state->used -= bytes;
    memset(state->pool + state->used, 0, bytes);
}

static void place(cases_text *state, cases_text_entry *entry, const cases_case_set *event, ev_bytes tail) {
    entry->start = 0;
    if (state->used > CASES_KEEP_POOL_BYTES || tail.len > CASES_KEEP_POOL_BYTES - state->used) {
        dropped(state);
        return;
    }
    entry->start = state->used;
    if (tail.len > 0u) memcpy(state->pool + state->used, tail.bytes, tail.len);
    state->used += tail.len;
    entry->title_bytes = event->title_bytes;
    entry->description_bytes = event->description_bytes;
}

static cases_text_entry *entry_for(cases_text *state, uint32_t case_id) {
    uint32_t count = entry_count(state);
    cases_text_entry *found = entry_of(state, case_id);
    if (found != NULL) return found;
    if (count >= CASES_KEEP_CASES) return NULL;
    memset(&state->entries[count], 0, sizeof state->entries[count]);
    state->entries[count].case_id = case_id;
    state->count = count + 1u;
    return &state->entries[count];
}

static bool text_fits(const cases_text *state, const cases_case_set *event, ev_bytes tail) {
    if (!cases_keep_accepts(event, tail.len) || (tail.bytes == NULL && tail.len != 0u)) return false;
    return tail.len <= cases_keep_room(state, event->case_id);
}

void cases_keep_text_on_case_set(cases_text *state, const ev_head *head, const cases_case_set *event, ev_bytes tail) {
    cases_text_entry *entry = NULL;
    (void)head;
    if (text_fits(state, event, tail)) entry = entry_for(state, event->case_id);
    if (entry == NULL || entry->erased != 0u) {
        dropped(state);
        return;
    }
    cut(state, entry);
    place(state, entry, event, tail);
}

void cases_keep_text_on_erased(cases_text *state, const ev_head *head, const cases_erased *event, ev_bytes tail) {
    cases_text_entry *entry = NULL;
    (void)head;
    (void)tail;
    if (event->target_kind != CASES_TARGET_CASE) return;
    entry = entry_of(state, event->target);
    if (entry == NULL) return;
    cut(state, entry);
    entry->erased = 1;
}

static const cases_text_entry *entry_seen(const cases_text *text, uint32_t case_id) {
    uint32_t count = entry_count(text);
    for (uint32_t index = 0; index < count; index++) {
        if (text->entries[index].case_id == case_id) return &text->entries[index];
    }
    return NULL;
}

static bool slice_holds(const cases_text *text, const cases_text_entry *entry) {
    uint32_t bytes = entry_bytes(entry);
    if (text->used > CASES_KEEP_POOL_BYTES || entry->erased != 0u || entry->title_bytes == 0u) return false;
    return entry->start <= text->used && bytes <= text->used - entry->start;
}

bool cases_keep_text_of(const cases_text *text, const cases_keep_case *found, cases_keep_texts *texts) {
    const cases_text_entry *entry = text == NULL || found == NULL ? NULL : entry_seen(text, found->case_id);
    if (entry == NULL || !slice_holds(text, entry)) return false;
    texts->title = (core_str_t){text->pool + entry->start, entry->title_bytes};
    texts->description = (core_str_t){text->pool + entry->start + entry->title_bytes, entry->description_bytes};
    return true;
}

uint32_t cases_keep_room(const cases_text *text, uint32_t case_id) {
    const cases_text_entry *entry = entry_seen(text, case_id);
    uint32_t room = 0;
    if (text->used > CASES_KEEP_POOL_BYTES) return 0;
    if (entry == NULL && entry_count(text) >= CASES_KEEP_CASES) return 0;
    room = CASES_KEEP_POOL_BYTES - text->used;
    if (entry != NULL && slice_holds(text, entry)) room += entry_bytes(entry);
    return room;
}
