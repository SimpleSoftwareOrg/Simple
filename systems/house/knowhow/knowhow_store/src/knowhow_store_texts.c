#include <stdbool.h>
#include <stdint.h>
#include <string.h>

#include "systems/house/knowhow/knowhow_store/src/knowhow_store_glue.h"

typedef struct knowhow_store_place {
    uint32_t index;
    uint32_t start;
    bool found;
} knowhow_store_place;

static uint32_t row_count(const knowhow_store_texts *texts) {
    return texts->count < KNOWHOW_STORE_ROWS ? texts->count : KNOWHOW_STORE_ROWS;
}

static knowhow_store_place find_row(const knowhow_store_texts *texts, uint32_t article, uint32_t version) {
    uint32_t count = row_count(texts);
    knowhow_store_place place = {.found = false};
    if (texts->used > KNOWHOW_STORE_POOL_BYTES) return place;
    for (place.index = 0; place.index < count; place.index++) {
        const knowhow_store_row *row = &texts->rows[place.index];
        if (row->bytes > texts->used - place.start) return place;
        place.found = row->article == article && row->version == version;
        if (place.found) return place;
        place.start += row->bytes;
    }
    return place;
}

static void remove_row(knowhow_store_texts *state, const knowhow_store_place *place) {
    uint32_t count = row_count(state);
    uint32_t bytes = state->rows[place->index].bytes;
    uint32_t after = state->used - place->start - bytes;
    memmove(state->pool + place->start, state->pool + place->start + bytes, after);
    memset(state->pool + place->start + after, 0, bytes);
    memmove(&state->rows[place->index], &state->rows[place->index + 1u], (count - place->index - 1u) * sizeof state->rows[0]);
    memset(&state->rows[count - 1u], 0, sizeof state->rows[0]);
    state->count = count - 1u;
    state->used -= bytes;
}

static void make_room(knowhow_store_texts *state, uint32_t need) {
    knowhow_store_place oldest = {.found = true};
    for (uint32_t tries = 0; tries < KNOWHOW_STORE_ROWS && state->count > 0u; tries++) {
        if (state->count < KNOWHOW_STORE_ROWS && need <= KNOWHOW_STORE_POOL_BYTES - state->used) return;
        remove_row(state, &oldest);
        if (state->dropped < UINT32_MAX) state->dropped++;
    }
}

void knowhow_store_texts_on_article_set(knowhow_store_texts *state, const ev_head *head, const knowhow_article_set *event,
                                        ev_bytes tail) {
    (void)head;
    if (!knowhow_keep_accepts(event, tail.len) || tail.bytes == NULL || (event->flags & KNOWHOW_FLAG_RESTORED) != 0u) return;
    if (find_row(state, event->article, event->version).found) return;
    make_room(state, tail.len);
    if (state->count >= KNOWHOW_STORE_ROWS || tail.len > KNOWHOW_STORE_POOL_BYTES - state->used) return;
    state->rows[state->count] = (knowhow_store_row){.article = event->article, .version = event->version, .bytes = tail.len};
    memcpy(state->pool + state->used, tail.bytes, tail.len);
    state->count++;
    state->used += tail.len;
}

void knowhow_store_texts_on_body_stored(knowhow_store_texts *state, const ev_head *head, const knowhow_body_stored *event) {
    knowhow_store_place place = find_row(state, event->article, event->version);
    (void)head;
    if (place.found && state->rows[place.index].bytes == event->bytes) remove_row(state, &place);
}

bool knowhow_store_text_of(const knowhow_store_texts *texts, uint32_t article, uint32_t version, core_str_t *text) {
    knowhow_store_place place = {.found = false};
    if (texts != NULL) place = find_row(texts, article, version);
    if (!place.found) return false;
    *text = (core_str_t){texts->pool + place.start, texts->rows[place.index].bytes};
    return true;
}
