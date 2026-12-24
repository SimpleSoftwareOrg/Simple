#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>
#include <string.h>

#include "lib/drv/outindex/src/outindex_parts.h"

enum { WORD_BYTES = 8, HALF_WORD = 32, BUCKET_SHIFT = 64 - 19 };

_Static_assert(sizeof(outindex_row) == 104, "a row of the file has 104 bytes and no gaps");
_Static_assert(offsetof(outindex_row, kind) == WORD_BYTES, "the sum stands first");
_Static_assert(OUTINDEX_BUCKETS == 1 << (64 - BUCKET_SHIFT), "a hash has one bucket");

static const uint64_t sum_start = 14695981039346656037u;
static const uint64_t sum_factor = 11400714819323198485u;
static const char head_mark[OUTINDEX_DIGEST_BYTES] = "outindex rows, form 1\n";

uint64_t outindex_sum(const void *bytes, size_t count) {
    const uint8_t *from = bytes;
    uint64_t sum = sum_start;
    for (size_t offset = 0; offset + WORD_BYTES <= count; offset += WORD_BYTES) {
        uint64_t word;
        memcpy(&word, from + offset, sizeof word);
        sum = (sum ^ word) * sum_factor;
        sum ^= sum >> HALF_WORD;
    }
    return sum;
}

static uint64_t sum_of(const outindex_row *row) {
    return outindex_sum(&row->kind, sizeof *row - offsetof(outindex_row, kind));
}

void outindex_seal(outindex_row *row) {
    row->sum = sum_of(row);
}

outindex_row outindex_head(uint64_t generation) {
    outindex_row head = {.kind = OUTINDEX_HEAD, .first = generation};
    memcpy(head.name.bytes, head_mark, sizeof head_mark);
    outindex_seal(&head);
    return head;
}

bool outindex_is_head(const outindex_row *row) {
    const outindex_row wanted = outindex_head(row->first);
    return row->first != 0u && memcmp(row, &wanted, sizeof wanted) == 0;
}

void outindex_table_clear(outindex *index) {
    index->count = 0;
    index->file_rows = 1;
    memset(index->buckets, 0, sizeof index->buckets);
    for (uint32_t number = 0; number < OUTINDEX_SLOTS; number++) {
        index->rows[1u + number] = (outindex_row){.kind = OUTINDEX_SLOT, .number = number};
        outindex_seal(&index->rows[1u + number]);
    }
}

static uint32_t home_of(const outindex_digest *key) {
    uint64_t word;
    memcpy(&word, key->bytes, sizeof word);
    return (word * sum_factor) >> BUCKET_SHIFT;
}

static uint32_t bucket_of(const outindex *index, const outindex_digest *key) {
    uint32_t bucket = home_of(key);
    while (index->buckets[bucket] != 0u && memcmp(&index->rows[index->buckets[bucket]].name, key, sizeof *key) != 0) {
        bucket = (bucket + 1u) % OUTINDEX_BUCKETS;
    }
    return bucket;
}

const outindex_row *outindex_table_find(const outindex *index, const outindex_digest *key) {
    const uint32_t place = index->buckets[bucket_of(index, key)];
    return place == 0u ? NULL : &index->rows[place];
}

static bool set_result(outindex *index, const outindex_row *row) {
    const uint32_t bucket = bucket_of(index, &row->name);
    if (index->buckets[bucket] == 0u) {
        if (index->count == OUTINDEX_KEYS) return false;
        index->buckets[bucket] = OUTINDEX_FIXED_ROWS + index->count;
        index->count++;
    }
    index->rows[index->buckets[bucket]] = *row;
    return true;
}

static void set_used(outindex *index, const outindex_row *row) {
    const uint32_t place = index->buckets[bucket_of(index, &row->name)];
    if (place == 0u) return;
    index->rows[place].number = row->number;
    outindex_seal(&index->rows[place]);
}

static void close_gap(outindex *index, uint32_t gap) {
    uint32_t bucket = gap;
    index->buckets[gap] = 0;
    for (;;) {
        bucket = (bucket + 1u) % OUTINDEX_BUCKETS;
        const uint32_t place = index->buckets[bucket];
        if (place == 0u) return;
        const uint32_t home = home_of(&index->rows[place].name);
        if (bucket - home < bucket - gap) continue;
        index->buckets[gap] = place;
        index->buckets[bucket] = 0;
        gap = bucket;
    }
}

static void set_gone(outindex *index, const outindex_row *row) {
    const uint32_t bucket = bucket_of(index, &row->name);
    const uint32_t place = index->buckets[bucket];
    const uint32_t last = OUTINDEX_FIXED_ROWS + index->count - 1u;
    if (place == 0u) return;
    index->buckets[bucket_of(index, &index->rows[last].name)] = place;
    index->rows[place] = index->rows[last];
    close_gap(index, bucket);
    index->count--;
}

bool outindex_table_apply(outindex *index, const outindex_row *row) {
    if (row->sum != sum_of(row)) return false;
    if (row->kind == OUTINDEX_RESULT) return set_result(index, row);
    if (row->kind == OUTINDEX_USED) set_used(index, row);
    if (row->kind == OUTINDEX_GONE) set_gone(index, row);
    if (row->kind == OUTINDEX_SLOT && row->number < OUTINDEX_SLOTS) index->rows[1u + row->number] = *row;
    return row->kind == OUTINDEX_USED || row->kind == OUTINDEX_GONE || (row->kind == OUTINDEX_SLOT && row->number < OUTINDEX_SLOTS);
}
