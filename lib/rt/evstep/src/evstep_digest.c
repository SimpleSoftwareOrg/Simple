#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>
#include <string.h>

#include "lib/rt/evstep/src/evstep_internal.h"

enum { SCRAMBLE_SHIFT_BEFORE_FIRST = 30, SCRAMBLE_SHIFT_BEFORE_SECOND = 27, SCRAMBLE_SHIFT_LAST = 31 };

static const uint64_t position_spacing = 0x9e3779b97f4a7c15u;
static const uint64_t length_salt = 0xd6e8feb86659fd93u;
static const uint64_t scramble_first = 0xbf58476d1ce4e5b9u;
static const uint64_t scramble_second = 0x94d049bb133111ebu;

static uint64_t scramble(uint64_t value) {
    value ^= value >> SCRAMBLE_SHIFT_BEFORE_FIRST;
    value *= scramble_first;
    value ^= value >> SCRAMBLE_SHIFT_BEFORE_SECOND;
    value *= scramble_second;
    return value ^ (value >> SCRAMBLE_SHIFT_LAST);
}

static uint64_t tail_word(const unsigned char *bytes, uint32_t count) {
    uint64_t word = 0;
    memcpy(&word, bytes, count);
    return word;
}

uint64_t evstep_word_term(uint64_t word, uint64_t position) {
    return scramble(word + (position + 1u) * position_spacing);
}

uint64_t evstep_word_sum(const unsigned char *bytes, uint32_t count, uint64_t first_word) {
    uint64_t sum = 0;
    uint64_t position_key = (first_word + 1u) * position_spacing;
    uint32_t index = 0;
    for (; count - index >= sizeof(uint64_t); index += sizeof(uint64_t)) {
        uint64_t word;
        memcpy(&word, bytes + index, sizeof word);
        sum += scramble(word + position_key);
        position_key += position_spacing;
    }
    if (index < count) sum += scramble(tail_word(bytes + index, count - index) + position_key);
    return sum;
}

uint64_t evstep_word_close(uint64_t sum, uint64_t count) {
    return scramble(sum + scramble(count + length_salt));
}

uint64_t evstep_word_digest(const unsigned char *bytes, uint32_t count) {
    return evstep_word_close(evstep_word_sum(bytes, count, 0), count);
}

uint64_t evstep_word_chain(uint64_t digest, uint64_t value) {
    return scramble(scramble(digest) + value);
}

static const unsigned char zero_page[EVSTEP_ZERO_PAGE];

static bool zero_block(const unsigned char *bytes) {
    uint64_t any = 0;
    for (uint32_t index = 0; index < EVSTEP_ZERO_BLOCK; index += sizeof(uint64_t)) {
        uint64_t word;
        memcpy(&word, bytes + index, sizeof word);
        any |= word;
    }
    return any == 0;
}

static bool zero_page_at(const unsigned char *bytes) {
    return memcmp(bytes, zero_page, EVSTEP_ZERO_PAGE) == 0;
}

static bool zero_run_at(const unsigned char *bytes) {
    return zero_page_at(bytes) && memcmp(bytes, bytes + EVSTEP_ZERO_PAGE, EVSTEP_ZERO_RUN - EVSTEP_ZERO_PAGE) == 0;
}

uint32_t evstep_zero_ahead(const unsigned char *bytes, uint32_t count) {
    uint32_t index = 0;
    while (count - index >= EVSTEP_ZERO_RUN && zero_run_at(bytes + index)) index += EVSTEP_ZERO_RUN;
    while (count - index >= EVSTEP_ZERO_PAGE && zero_page_at(bytes + index)) index += EVSTEP_ZERO_PAGE;
    return index;
}

bool evstep_zero(const unsigned char *bytes, uint64_t count) {
    uint64_t index = 0;
    while (index < count) {
        size_t part = count - index < EVSTEP_ZERO_PAGE ? (size_t)(count - index) : EVSTEP_ZERO_PAGE;
        if (memcmp(bytes + index, zero_page, part) != 0) return false;
        index += part;
    }
    return true;
}

uint64_t evstep_lifted_term(uint64_t word, uint64_t position) {
    return evstep_word_term(word, position) - evstep_word_term(0, position);
}

static uint64_t lifted_part(const unsigned char *bytes, uint32_t count, uint64_t first_word) {
    uint64_t sum = 0;
    uint64_t position = first_word;
    for (uint32_t index = 0; index < count; index += sizeof(uint64_t)) {
        uint64_t word = 0;
        memcpy(&word, bytes + index, count - index < sizeof word ? count - index : sizeof word);
        if (word != 0) sum += evstep_lifted_term(word, position);
        position++;
    }
    return sum;
}

uint64_t evstep_lifted_blocks(const unsigned char *bytes, uint32_t count, uint64_t first_word) {
    uint64_t sum = 0;
    uint32_t index = 0;
    for (; count - index >= EVSTEP_ZERO_BLOCK; index += EVSTEP_ZERO_BLOCK) {
        if (zero_block(bytes + index)) continue;
        sum += lifted_part(bytes + index, EVSTEP_ZERO_BLOCK, first_word + index / sizeof(uint64_t));
    }
    if (index < count) sum += lifted_part(bytes + index, count - index, first_word + index / sizeof(uint64_t));
    return sum;
}

uint64_t evstep_lifted_sum(const unsigned char *bytes, uint32_t count, uint64_t first_word) {
    uint64_t sum = 0;
    uint32_t index = evstep_zero_ahead(bytes, count);
    while (count - index >= EVSTEP_ZERO_PAGE) {
        sum += evstep_lifted_blocks(bytes + index, EVSTEP_ZERO_PAGE, first_word + index / sizeof(uint64_t));
        index += EVSTEP_ZERO_PAGE;
        index += evstep_zero_ahead(bytes + index, count - index);
    }
    return sum + evstep_lifted_blocks(bytes + index, count - index, first_word + index / sizeof(uint64_t));
}
