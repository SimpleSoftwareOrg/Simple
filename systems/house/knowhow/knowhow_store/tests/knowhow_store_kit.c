#include "systems/house/knowhow/knowhow_store/tests/knowhow_store_kit.h"

#include <string.h>

static _Alignas(8) unsigned char payload_room[KIT_PAYLOAD_BYTES];

void store_kit_fold(knowhow_store_state *state, uint16_t kind, const void *payload, uint32_t bytes) {
    ev_head head = {.len = bytes, .kind = kind, .seq = 1, .time_us = knowhow_kit_time_us};
    const ev_selector *selector = &knowhow_store_module.selectors[0];
    for (uint16_t fold = 0; fold < selector->fold_count; fold++) {
        if (selector->folds[fold].kind == kind) selector->folds[fold].fold(&state->texts, &head, payload);
    }
}

void store_kit_set(knowhow_store_state *state, uint32_t article, uint32_t version, const char *body) {
    knowhow_kit_article spec = {.article = article, .version = version, .editor = KIT_EDITOR, .access = KNOWHOW_ACCESS_STAFF,
                                .texts = {"T", body, "", ""}};
    uint32_t bytes = knowhow_kit_payload(&spec, payload_room, sizeof payload_room);
    store_kit_fold(state, KNOWHOW_ARTICLE_SET, payload_room, bytes);
}

void store_kit_stored(knowhow_store_state *state, uint32_t article, uint32_t version, uint32_t bytes) {
    knowhow_body_stored event = {.article = article, .version = version, .bytes = bytes};
    store_kit_fold(state, KNOWHOW_BODY_STORED, &event, sizeof event);
}

bool store_kit_sound(const knowhow_store_state *state) {
    const knowhow_store_texts *texts = &state->texts;
    uint32_t total = 0;
    if (texts->count > KNOWHOW_STORE_ROWS || texts->used > KNOWHOW_STORE_POOL_BYTES) return false;
    for (uint32_t index = 0; index < texts->count; index++) {
        const knowhow_store_row *row = &texts->rows[index];
        core_str_t text;
        if (row->article == 0u || row->version == 0u || row->bytes == 0u) return false;
        if (!knowhow_store_text_of(texts, row->article, row->version, &text)) return false;
        if (text.ptr != texts->pool + total || text.len != row->bytes) return false;
        total += row->bytes;
    }
    return total == texts->used;
}

bool store_kit_holds(const knowhow_store_state *state, uint32_t article, uint32_t version, const char *text) {
    core_str_t held;
    if (!knowhow_store_text_of(&state->texts, article, version, &held)) return false;
    return held.len == strlen(text) && memcmp(held.ptr, text, held.len) == 0;
}
