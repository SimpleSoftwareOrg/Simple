#include "systems/house/knowhow/knowhow_keep/tests/knowhow_keep_kit.h"

#include <string.h>

static _Alignas(8) unsigned char kit_payload[KIT_PAYLOAD_BYTES];
const int64_t knowhow_kit_time_us = 1797000000000000;
static uint64_t kit_seq = 1;
static int64_t kit_time = 1797000000000000;

static uint32_t length_of(const char *text) {
    return text == NULL ? 0u : (strlen(text) & UINT32_MAX);
}

uint32_t knowhow_kit_payload(const knowhow_kit_article *spec, unsigned char *payload, uint32_t cap) {
    knowhow_article_set event = {.article = spec->article, .version = spec->version, .editor = spec->editor,
                                 .category = spec->category, .access = spec->access, .flags = spec->flags,
                                 .title_bytes = length_of(spec->texts[0]) & UINT16_MAX, .body_bytes = length_of(spec->texts[1]) & UINT16_MAX,
                                 .steps_bytes = length_of(spec->texts[2]) & UINT16_MAX, .tags_bytes = length_of(spec->texts[3]) & UINT16_MAX};
    uint32_t used = sizeof event;
    for (uint32_t part = 0; part < KNOWHOW_KEEP_PARTS; part++) {
        uint32_t length = length_of(spec->texts[part]);
        if (used + length > cap) return 0;
        if (length > 0u) memcpy(payload + used, spec->texts[part], length);
        used += length;
    }
    memcpy(payload, &event, sizeof event);
    return used;
}

void knowhow_kit_at(int64_t time_us) {
    kit_time = time_us;
}

void knowhow_kit_fold(knowhow_keep_state *state, uint16_t kind, const void *payload, uint32_t bytes) {
    ev_head head = {.len = bytes, .kind = kind, .seq = kit_seq, .time_us = kit_time};
    kit_seq++;
    for (uint16_t index = 0; index < knowhow_keep_module.selector_count; index++) {
        const ev_selector *selector = &knowhow_keep_module.selectors[index];
        void *place = &state->book;
        if (index != 0u) place = &state->text;
        for (uint16_t fold = 0; fold < selector->fold_count; fold++) {
            if (selector->folds[fold].kind == kind) selector->folds[fold].fold(place, &head, payload);
        }
    }
}

void knowhow_kit_set(knowhow_keep_state *state, const knowhow_kit_article *spec) {
    uint32_t bytes = knowhow_kit_payload(spec, kit_payload, sizeof kit_payload);
    knowhow_kit_fold(state, KNOWHOW_ARTICLE_SET, kit_payload, bytes);
}

void knowhow_kit_hash(uint32_t article, uint32_t version, uint8_t *hash) {
    for (uint32_t index = 0; index < KNOWHOW_HASH_BYTES; index++) hash[index] = (article + version * 7u + index) & UINT8_MAX;
}

void knowhow_kit_stored(knowhow_keep_state *state, uint32_t article, uint32_t version, uint32_t bytes) {
    knowhow_body_stored event = {.article = article, .version = version, .bytes = bytes};
    knowhow_kit_hash(article, version, event.hash);
    knowhow_kit_fold(state, KNOWHOW_BODY_STORED, &event, sizeof event);
}

void knowhow_kit_started(knowhow_keep_state *state, uint64_t starts) {
    ev_started event = {.starts = starts};
    knowhow_kit_fold(state, EV_KIND_STARTED, &event, sizeof event);
}

static bool entries_sound(const knowhow_text *text) {
    uint64_t total = 0;
    if (text->count > KNOWHOW_KEEP_ARTICLES || text->used > KNOWHOW_KEEP_POOL_BYTES) return false;
    for (uint32_t index = 0; index < text->count; index++) {
        const knowhow_text_entry *entry = &text->entries[index];
        if (entry->article == 0u) return false;
        if (entry->bytes == 0u) continue;
        if ((uint64_t)entry->start + entry->bytes > text->used) return false;
        if (entry->bytes != knowhow_keep_total(entry->sizes) + KNOWHOW_KEEP_GAPS) return false;
        total += entry->bytes;
    }
    return total == text->used;
}

static bool book_sound(const knowhow_book *book) {
    if (book->count > KNOWHOW_KEEP_ARTICLES) return false;
    for (uint32_t index = 0; index < book->count; index++) {
        const knowhow_keep_article *article = &book->articles[index];
        if (article->article == 0u || article->kept == 0u || article->kept > KNOWHOW_KEEP_VERSIONS) return false;
        if (article->versions[article->kept - 1u].number != article->latest) return false;
    }
    return true;
}

bool knowhow_kit_sound(const knowhow_keep_state *state) {
    return book_sound(&state->book) && entries_sound(&state->text) && state->book.count == state->text.count;
}
