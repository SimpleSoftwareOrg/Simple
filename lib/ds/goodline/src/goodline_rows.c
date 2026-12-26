#include <stdbool.h>
#include <stdint.h>
#include <string.h>

#include "lib/ds/goodline/goodline.h"
#include "lib/ds/goodline/src/goodline_internal.h"

uint32_t goodline_oldest_rank(const goodline *line) {
    return line->landed > GOODLINE_LANDINGS ? line->landed - GOODLINE_LANDINGS + 1u : 1u;
}

const goodline_landing *goodline_at(const goodline *line, uint32_t rank) {
    if (rank < goodline_oldest_rank(line) || rank > line->landed) return 0;
    return &line->landings[rank % GOODLINE_LANDINGS];
}

uint32_t goodline_rank(const goodline *line, uint32_t landing) {
    uint32_t oldest = goodline_oldest_rank(line);
    uint32_t rank = line->landed;
    uint32_t between = 0;
    while (rank >= oldest && line->landings[rank % GOODLINE_LANDINGS].number > landing) rank--;
    if (rank >= oldest || oldest == 1) return rank;
    between = line->landings[oldest % GOODLINE_LANDINGS].number - landing - 1u;
    return rank > between ? rank - between : 0;
}

const goodline_landing *goodline_find(const goodline *line, uint32_t landing) {
    const goodline_landing *row = goodline_at(line, goodline_rank(line, landing));
    return row != 0 && row->number == landing ? row : 0;
}

goodline_landing *goodline_row(goodline *line, uint32_t landing) {
    const goodline_landing *row = goodline_find(line, landing);
    return row != 0 ? &line->landings[row - line->landings] : 0;
}

bool goodline_same_tree(const uint8_t *left, const uint8_t *right) {
    return memcmp(left, right, GOODLINE_TREE_BYTES) == 0;
}
