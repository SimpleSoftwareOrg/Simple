#include <string.h>

#include "lib/fmt/sha256/sha256.h"
#include "systems/pictures/shared/nights/src/nights_internal.h"

enum { READ_TAG_BYTES = 6 };

static const uint8_t read_tag[READ_TAG_BYTES] = {'N', 'I', 'G', 'H', 'T', 1};

static uint32_t read_put(uint8_t *out, uint32_t used, uint64_t value, uint32_t bytes) {
    for (uint32_t index = 0; index < bytes; index++) out[used + index] = (value >> (index * 8u)) & UINT8_MAX;
    return used + bytes;
}

static uint32_t read_text(uint8_t *out, uint32_t used, const char *text, uint32_t bytes) {
    used = read_put(out, used, bytes, 2);
    if (bytes > 0) memcpy(out + used, text, bytes);
    return used + bytes;
}

void nights_hash(nights_book *book, nights_night *night) {
    memset(night->facts, 0, sizeof night->facts);
    if ((night->parts & NIGHTS_HAS_CORE) == 0 || night->name_bytes > NIGHTS_NAME || night->djs_bytes > NIGHTS_DJS) return;
    memcpy(book->scratch, read_tag, READ_TAG_BYTES);
    uint32_t used = read_put(book->scratch, READ_TAG_BYTES, (uint64_t)night->start_s, 8);
    used = read_text(book->scratch, used, night->name, night->name_bytes);
    used = read_text(book->scratch, used, night->djs, night->djs_bytes);
    if (!sha256_of(book->scratch, used, night->facts)) nights_count(&book->unapplied);
    memset(book->scratch, 0, sizeof book->scratch);
}

bool nights_facts(const nights_night *night, uint8_t *out) {
    if (night == NULL || (night->parts & NIGHTS_HAS_CORE) == 0) return false;
    memcpy(out, night->facts, sizeof night->facts);
    return true;
}

const nights_night *nights_find(const nights_book *book, const uint8_t *event_id) {
    for (uint32_t index = 0; index < NIGHTS_COUNT; index++) {
        const nights_night *night = &book->nights[index];
        if ((night->parts & NIGHTS_HAS_CORE) == 0) continue;
        if (memcmp(night->event_id, event_id, NIGHTS_ID_BYTES) == 0) return night;
    }
    return NULL;
}

static bool read_earlier(const nights_night *left, const nights_night *right) {
    if (left->start_s != right->start_s) return left->start_s < right->start_s;
    return memcmp(left->event_id, right->event_id, NIGHTS_ID_BYTES) < 0;
}

static bool read_wanted(const nights_night *night, int64_t from_s, int64_t to_s, const nights_night *after) {
    if ((night->parts & NIGHTS_HAS_CORE) == 0 || night->start_s < from_s || night->start_s >= to_s) return false;
    return after == NULL || read_earlier(after, night);
}

const nights_night *nights_next(const nights_book *book, int64_t from_s, int64_t to_s, const nights_night *after) {
    const nights_night *next = NULL;
    for (uint32_t index = 0; index < NIGHTS_COUNT; index++) {
        const nights_night *night = &book->nights[index];
        if (!read_wanted(night, from_s, to_s, after)) continue;
        if (next == NULL || read_earlier(night, next)) next = night;
    }
    return next;
}

uint8_t nights_missing(const nights_night *night) {
    uint8_t unnamed = (night->parts & NIGHTS_HAS_NAME) == 0 ? NIGHTS_HAS_NAME : 0;
    return night->missing | unnamed;
}

const nights_ok *nights_ok_of(const nights_night *night, const uint8_t *facts) {
    for (uint32_t index = 0; index < NIGHTS_OKS; index++) {
        const nights_ok *kept = &night->oks[index];
        if (kept->held != 0 && memcmp(kept->facts, facts, NIGHTS_HASH_BYTES) == 0) return kept;
    }
    return NULL;
}
