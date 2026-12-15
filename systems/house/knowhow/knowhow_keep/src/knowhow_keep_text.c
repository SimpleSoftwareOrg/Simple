#include <stdbool.h>
#include <stdint.h>
#include <string.h>

#include "systems/house/knowhow/knowhow_keep/src/knowhow_keep_glue.h"

static void dropped(knowhow_text *state) {
    if (state->dropped < UINT32_MAX) state->dropped++;
}

static uint32_t entry_count(const knowhow_text *state) {
    return state->count < KNOWHOW_KEEP_ARTICLES ? state->count : KNOWHOW_KEEP_ARTICLES;
}

static knowhow_text_entry *entry_for(knowhow_text *state, uint32_t article, bool *found) {
    uint32_t count = entry_count(state);
    *found = false;
    for (uint32_t index = 0; index < count; index++) {
        if (state->entries[index].article != article) continue;
        *found = true;
        return &state->entries[index];
    }
    if (count >= KNOWHOW_KEEP_ARTICLES) return NULL;
    memset(&state->entries[count], 0, sizeof state->entries[count]);
    return &state->entries[count];
}

static void shift_after(knowhow_text *state, uint32_t end, uint32_t bytes) {
    uint32_t count = entry_count(state);
    for (uint32_t index = 0; index < count; index++) {
        knowhow_text_entry *other = &state->entries[index];
        if (other->bytes > 0u && other->start >= end) other->start -= bytes;
    }
}

static void cut(knowhow_text *state, knowhow_text_entry *entry) {
    uint32_t end = 0;
    uint32_t bytes = entry->bytes;
    entry->bytes = 0;
    if (bytes == 0u || state->used > KNOWHOW_KEEP_POOL_BYTES || entry->start > state->used || bytes > state->used - entry->start) return;
    end = entry->start + bytes;
    memmove(state->pool + entry->start, state->pool + end, state->used - end);
    shift_after(state, end, bytes);
    state->used -= bytes;
    memset(state->pool + state->used, 0, bytes);
}

static void put_part(knowhow_text *state, const unsigned char *bytes, uint32_t length, bool last) {
    if (length > 0u) memcpy(state->pool + state->used, bytes, length);
    state->used += length;
    if (last) return;
    state->pool[state->used] = '\n';
    state->used++;
}

static void place(knowhow_text *state, knowhow_text_entry *entry, ev_bytes tail) {
    uint32_t need = tail.len + KNOWHOW_KEEP_GAPS;
    uint32_t read = 0;
    entry->start = 0;
    if (state->used > KNOWHOW_KEEP_POOL_BYTES || need > KNOWHOW_KEEP_POOL_BYTES - state->used) {
        dropped(state);
        return;
    }
    entry->start = state->used;
    for (uint32_t part = 0; part < KNOWHOW_KEEP_PARTS; part++) {
        put_part(state, tail.bytes + read, entry->sizes[part], part + 1u == KNOWHOW_KEEP_PARTS);
        read += entry->sizes[part];
    }
    entry->bytes = need;
}

void knowhow_keep_text_on_article_set(knowhow_text *state, const ev_head *head, const knowhow_article_set *event, ev_bytes tail) {
    bool found = false;
    knowhow_text_entry *entry = NULL;
    (void)head;
    if (!knowhow_keep_accepts(event, tail.len) || (tail.bytes == NULL && tail.len != 0u)) {
        dropped(state);
        return;
    }
    entry = entry_for(state, event->article, &found);
    if (entry == NULL || (found && event->version <= entry->version)) {
        dropped(state);
        return;
    }
    if (!found) state->count = entry_count(state) + 1u;
    cut(state, entry);
    *entry = (knowhow_text_entry){.article = event->article, .version = event->version,
                                  .sizes = {event->title_bytes, event->body_bytes, event->steps_bytes, event->tags_bytes}};
    place(state, entry, tail);
}
