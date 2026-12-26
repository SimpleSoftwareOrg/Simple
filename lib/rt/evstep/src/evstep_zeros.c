#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#include "lib/rt/evstep/src/evstep_internal.h"

enum { WORD_BYTES = sizeof(uint64_t) };

typedef struct part {
    const unsigned char *bytes;
    uint32_t count;
    uint64_t first_word;
} part;

static uint64_t read_sum(const evstep_tally *tally, const unsigned char *bytes, uint32_t count, uint64_t first_word) {
    if (tally->cache.pages == NULL || tally->cache.count == 0) return evstep_lifted_sum(bytes, count, first_word);
    return evstep_cached_sum(&tally->cache, bytes, count, first_word);
}

static uint64_t between(const evstep_tally *tally, const part *whole, uint32_t from, uint32_t upto) {
    return read_sum(tally, whole->bytes + from, upto - from, whole->first_word + from / WORD_BYTES);
}

static bool words_inside(const part *whole, uint32_t from, const evstep_stretch *found, evstep_stretch *zeros) {
    uint32_t left = whole->count - from;
    uint32_t lead;
    if (found->offset > left || found->bytes > left - found->offset) return false;
    lead = (WORD_BYTES - found->offset % WORD_BYTES) % WORD_BYTES;
    if (found->bytes < lead + WORD_BYTES) return false;
    zeros->offset = from + found->offset + lead;
    zeros->bytes = (found->bytes - lead) / WORD_BYTES * WORD_BYTES;
    return true;
}

static uint32_t skip_listed(const evstep_tally *tally, const part *whole, uint32_t from, uint64_t *sum) {
    const evstep_stretch *found = NULL;
    uint32_t number = tally->teller->zeros(tally->teller->context, whole->bytes + from, whole->count - from, &found);
    uint32_t index = from;
    for (uint32_t row = 0; row < number; row++) {
        evstep_stretch zeros;
        if (!words_inside(whole, from, &found[row], &zeros) || zeros.offset < index) continue;
        *sum += between(tally, whole, index, zeros.offset);
        index = zeros.offset + zeros.bytes;
    }
    return index;
}

uint64_t evstep_part_sum(const evstep_tally *tally, const unsigned char *bytes, uint32_t count, uint64_t first_word) {
    part whole = {.bytes = bytes, .count = count, .first_word = first_word};
    uint64_t sum = 0;
    uint32_t index = 0;
    bool asks = tally->teller != NULL && tally->teller->zeros != NULL;
    if (!tally->lifted) return evstep_word_sum(bytes, count, first_word);
    while (asks && index < count) {
        uint32_t next = skip_listed(tally, &whole, index, &sum);
        if (next == index) break;
        index = next;
    }
    return sum + between(tally, &whole, index, count);
}
