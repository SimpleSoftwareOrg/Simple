#include <stdbool.h>
#include <stdint.h>

#include "systems/house/knowhow/knowhow_keep/knowhow_keep.h"

static const uint64_t mix_step = 0x9e3779b97f4a7c15u;
static const uint64_t mix_first = 0xbf58476d1ce4e5b9u;
static const uint64_t mix_second = 0x94d049bb133111ebu;
static const uint16_t part_limits[KNOWHOW_KEEP_PARTS] = {KNOWHOW_TITLE_MAX, KNOWHOW_TEXT_MAX, KNOWHOW_STEPS_MAX, KNOWHOW_TAGS_MAX};

enum { MIX_SHIFT_FIRST = 30, MIX_SHIFT_SECOND = 27, MIX_SHIFT_LAST = 31, ID_SHIFT = 32 };

uint64_t knowhow_keep_mix(uint64_t value) {
    uint64_t mixed = value + mix_step;
    mixed = (mixed ^ (mixed >> MIX_SHIFT_FIRST)) * mix_first;
    mixed = (mixed ^ (mixed >> MIX_SHIFT_SECOND)) * mix_second;
    return mixed ^ (mixed >> MIX_SHIFT_LAST);
}

uint32_t knowhow_keep_total(const uint16_t *sizes) {
    uint32_t total = 0;
    for (uint32_t part = 0; part < KNOWHOW_KEEP_PARTS; part++) total += sizes[part];
    return total;
}

static bool sizes_hold(const uint16_t *sizes) {
    if (sizes[KNOWHOW_PART_TITLE] < KNOWHOW_TITLE_MIN) return false;
    for (uint32_t part = 0; part < KNOWHOW_KEEP_PARTS; part++) {
        if (sizes[part] > part_limits[part]) return false;
    }
    return knowhow_keep_total(sizes) <= KNOWHOW_TEXT_MAX;
}

bool knowhow_keep_accepts(const knowhow_article_set *event, uint32_t tail_bytes) {
    uint16_t sizes[KNOWHOW_KEEP_PARTS] = {event->title_bytes, event->body_bytes, event->steps_bytes, event->tags_bytes};
    if (event->article == 0u || event->version == 0u || event->editor == 0u) return false;
    if (event->access < KNOWHOW_ACCESS_STAFF || event->access > KNOWHOW_ACCESS_OWNERS) return false;
    if (event->category > KNOWHOW_CATEGORY_MAX || event->flags > KNOWHOW_FLAGS_ALL) return false;
    return sizes_hold(sizes) && knowhow_keep_total(sizes) == tail_bytes;
}

uint32_t knowhow_keep_count(const knowhow_book *book) {
    return book->count < KNOWHOW_KEEP_ARTICLES ? book->count : KNOWHOW_KEEP_ARTICLES;
}

const knowhow_keep_article *knowhow_keep_find(const knowhow_book *book, uint32_t article) {
    uint32_t count = 0;
    if (book == NULL || article == 0u) return NULL;
    count = knowhow_keep_count(book);
    for (uint32_t index = 0; index < count; index++) {
        if (book->articles[index].article == article) return &book->articles[index];
    }
    return NULL;
}

uint32_t knowhow_keep_kept(const knowhow_keep_article *article) {
    return article->kept < KNOWHOW_KEEP_VERSIONS ? article->kept : KNOWHOW_KEEP_VERSIONS;
}

const knowhow_keep_version *knowhow_keep_version_of(const knowhow_keep_article *article, uint32_t version) {
    uint32_t kept = 0;
    if (article == NULL || version == 0u) return NULL;
    kept = knowhow_keep_kept(article);
    for (uint32_t index = 0; index < kept; index++) {
        if (article->versions[index].number == version) return &article->versions[index];
    }
    return NULL;
}

const knowhow_keep_version *knowhow_keep_latest(const knowhow_keep_article *article) {
    return knowhow_keep_version_of(article, article == NULL ? 0u : article->latest);
}

uint32_t knowhow_keep_new_id(const knowhow_book *book, uint64_t salt) {
    uint64_t value = book->seed ^ salt;
    for (uint32_t tries = 0; tries < KNOWHOW_KEEP_ID_TRIES; tries++) {
        uint32_t candidate = 0;
        value = knowhow_keep_mix(value);
        candidate = (value >> ID_SHIFT) & UINT32_MAX;
        if (candidate != 0u && knowhow_keep_find(book, candidate) == NULL) return candidate;
    }
    return 0;
}
