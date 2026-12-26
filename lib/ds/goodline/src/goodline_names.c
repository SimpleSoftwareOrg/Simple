#include <stdbool.h>
#include <stdint.h>

#include "lib/ds/goodline/goodline.h"
#include "lib/ds/goodline/src/goodline_internal.h"

enum { WORD_BITS = 32 };

uint32_t goodline_place_of(const goodline *line, uint32_t check) {
    uint32_t place = 0;
    while (place < GOODLINE_NAMES && line->names[place] != check) place++;
    return place;
}

bool goodline_has_name(const goodline_landing *row, uint32_t place) {
    return place < GOODLINE_NAMES && (row->named[place / WORD_BITS] >> place % WORD_BITS & 1u) != 0;
}

static uint32_t free_place(const goodline *line) {
    goodline_landing used = {0};
    uint32_t place = 0;
    for (uint32_t index = 0; index < GOODLINE_LANDINGS; index++) {
        for (uint32_t word = 0; word < GOODLINE_NAME_WORDS; word++) used.named[word] |= line->landings[index].named[word];
    }
    while (place < GOODLINE_NAMES && goodline_has_name(&used, place)) place++;
    return place;
}

void goodline_hold(goodline *line, goodline_landing *row, uint32_t check) {
    uint32_t place = goodline_place_of(line, check);
    row->held = 1;
    if (place == GOODLINE_NAMES) place = free_place(line);
    if (place == GOODLINE_NAMES) {
        row->unnamed = 1;
        return;
    }
    line->names[place] = check;
    row->named[place / WORD_BITS] |= 1u << place % WORD_BITS;
}
