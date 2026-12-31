#include "systems/house/knowhow/knowhow_store/src/knowhow_store_glue.h"
#include "systems/house/knowhow/knowhow_store/tests/knowhow_store_kit.h"

#include <string.h>

static _Alignas(8) unsigned char payload_room[KIT_PAYLOAD_BYTES];

void store_kit_fold(knowhow_store_state *state, uint16_t kind, const void *payload, uint32_t bytes) {
    ev_head head = {.len = bytes, .kind = kind, .seq = 1, .time_us = knowhow_kit_time_us};
    if (kind == KNOWHOW_ARTICLE_SET) {
        knowhow_article_set event;
        uint32_t fixed = sizeof event;
        ev_bytes tail = {.bytes = (const unsigned char *)payload + fixed, .len = bytes - fixed};
        memcpy(&event, payload, sizeof event);
        knowhow_store_texts_on_article_set(&state->texts, &head, &event, tail);
    } else if (kind == KNOWHOW_BODY_STORED) {
        knowhow_body_stored event;
        memcpy(&event, payload, sizeof event);
        knowhow_store_texts_on_body_stored(&state->texts, &head, &event);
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
