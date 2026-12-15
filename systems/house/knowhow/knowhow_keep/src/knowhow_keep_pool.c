#include <stdbool.h>
#include <stdint.h>

#include "systems/house/knowhow/knowhow_keep/knowhow_keep.h"

static const knowhow_text_entry *entry_of(const knowhow_text *text, uint32_t article) {
    uint32_t count = text->count < KNOWHOW_KEEP_ARTICLES ? text->count : KNOWHOW_KEEP_ARTICLES;
    for (uint32_t index = 0; index < count; index++) {
        if (text->entries[index].article == article) return &text->entries[index];
    }
    return NULL;
}

static bool slice_holds(const knowhow_text *text, const knowhow_text_entry *entry) {
    uint32_t total = knowhow_keep_total(entry->sizes);
    if (text->used > KNOWHOW_KEEP_POOL_BYTES || entry->bytes != total + KNOWHOW_KEEP_GAPS) return false;
    return entry->start <= text->used && entry->bytes <= text->used - entry->start;
}

static bool same_sizes(const knowhow_text_entry *entry, const knowhow_keep_version *version) {
    for (uint32_t part = 0; part < KNOWHOW_KEEP_PARTS; part++) {
        if (entry->sizes[part] != version->sizes[part]) return false;
    }
    return true;
}

bool knowhow_keep_text_of(const knowhow_text *text, uint32_t article, const knowhow_keep_version *version,
                          knowhow_keep_parts *parts) {
    const knowhow_text_entry *entry = text == NULL || version == NULL ? NULL : entry_of(text, article);
    uint32_t place = 0;
    if (entry == NULL || entry->version != version->number || !same_sizes(entry, version) || !slice_holds(text, entry)) return false;
    place = entry->start;
    for (uint32_t part = 0; part < KNOWHOW_KEEP_PARTS; part++) {
        parts->parts[part] = (core_str_t){text->pool + place, entry->sizes[part]};
        place += entry->sizes[part] + 1u;
    }
    return true;
}

uint32_t knowhow_keep_room(const knowhow_text *text, uint32_t article) {
    const knowhow_text_entry *entry = entry_of(text, article);
    uint32_t room = 0;
    if (text->used > KNOWHOW_KEEP_POOL_BYTES) return 0;
    room = KNOWHOW_KEEP_POOL_BYTES - text->used;
    if (entry != NULL && slice_holds(text, entry)) room += entry->bytes;
    return room;
}
