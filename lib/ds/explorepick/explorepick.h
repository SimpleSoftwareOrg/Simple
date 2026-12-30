#ifndef LIB_DS_EXPLOREPICK_EXPLOREPICK_H
#define LIB_DS_EXPLOREPICK_EXPLOREPICK_H

#include <stdbool.h>
#include <stdint.h>

enum { EXPLOREPICK_ROWS = 1024, EXPLOREPICK_DULL_PIECES = 20, EXPLOREPICK_ONE_IN = 10, EXPLOREPICK_SEEDS = 999999999 };

typedef enum { EXPLOREPICK_CHANGED = 1, EXPLOREPICK_RELEASING, EXPLOREPICK_LIVE, EXPLOREPICK_REST } explorepick_rank;

typedef struct explorepick_row {
    uint64_t number;
    uint64_t version;
    uint64_t next_piece;
    uint64_t pieces;
    uint64_t dull_pieces;
    uint64_t dropped;
    uint64_t steps;
    uint64_t finds;
    uint32_t kind;
    uint32_t weight;
    explorepick_rank rank;
    bool paused;
} explorepick_row;

typedef struct explorepick_table {
    explorepick_row *rows;
    uint32_t count;
} explorepick_table;

typedef struct explorepick_choice {
    uint64_t piece;
    uint32_t row;
    uint32_t seed;
    bool found;
} explorepick_choice;

typedef struct explorepick_result {
    uint64_t version;
    uint64_t steps;
    uint64_t new_things;
    uint64_t finds;
    uint32_t pieces;
    uint32_t dropped;
} explorepick_result;

__attribute__((warn_unused_result)) explorepick_choice explorepick_next(const explorepick_table *table, uint64_t draw);
__attribute__((warn_unused_result)) bool explorepick_ended(explorepick_row *row, const explorepick_result *result);
void explorepick_renew(explorepick_row *row, uint64_t version);

#endif
