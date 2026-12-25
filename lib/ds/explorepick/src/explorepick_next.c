#include "lib/ds/explorepick/explorepick.h"

#include <stdbool.h>
#include <stdint.h>

enum { WISH_ANY = 0, WISH_ALL = EXPLOREPICK_REST + 1 };

static const uint64_t seed_step = 618033988u;

static uint64_t mixed(uint64_t value) {
    value = (value ^ (value >> 30u)) * 0xBF58476D1CE4E5B9u;
    value = (value ^ (value >> 27u)) * 0x94D049BB133111EBu;
    return value ^ (value >> 31u);
}

static uint32_t seed_of(const explorepick_row *row) {
    uint64_t begin = mixed(mixed(row->number) ^ row->version) % EXPLOREPICK_SEEDS;
    uint64_t place = begin + row->next_piece % EXPLOREPICK_SEEDS * seed_step;
    return (place % EXPLOREPICK_SEEDS + 1u) & UINT32_MAX;
}

static uint32_t rank_of(const explorepick_row *row) {
    bool known = row->rank >= EXPLOREPICK_CHANGED && row->rank <= EXPLOREPICK_REST;
    return known ? row->rank : EXPLOREPICK_REST;
}

static bool is_fresh(const explorepick_row *row) {
    return !row->paused && row->dull_pieces < EXPLOREPICK_DULL_PIECES;
}

static uint32_t best_rank(const explorepick_table *table) {
    uint32_t best = WISH_ALL;
    for (uint32_t index = 0; index < table->count; index++) {
        const explorepick_row *row = &table->rows[index];
        if (is_fresh(row) && rank_of(row) < best) best = rank_of(row);
    }
    return best;
}

static uint64_t share_of(const explorepick_row *row, uint32_t wish) {
    if (row->paused) return 0;
    if (wish == WISH_ANY) return 1;
    if (wish != WISH_ALL && (!is_fresh(row) || rank_of(row) != wish)) return 0;
    return row->weight != 0 ? row->weight : 1u;
}

static uint64_t whole_share(const explorepick_table *table, uint32_t wish) {
    uint64_t whole = 0;
    for (uint32_t index = 0; index < table->count; index++) whole += share_of(&table->rows[index], wish);
    return whole;
}

static uint32_t drawn_row(const explorepick_table *table, uint32_t wish, uint64_t place) {
    uint32_t index = 0;
    while (place >= share_of(&table->rows[index], wish)) {
        place -= share_of(&table->rows[index], wish);
        index++;
    }
    return index;
}

explorepick_choice explorepick_next(const explorepick_table *table, uint64_t draw) {
    explorepick_choice choice = {0};
    uint32_t wish = WISH_ANY;
    uint64_t whole = 0;
    if (table->count > EXPLOREPICK_ROWS) return choice;
    if (draw % EXPLOREPICK_ONE_IN != 0) wish = best_rank(table);
    whole = whole_share(table, wish);
    if (whole == 0) return choice;
    choice.row = drawn_row(table, wish, draw / EXPLOREPICK_ONE_IN % whole);
    choice.piece = table->rows[choice.row].next_piece;
    choice.seed = seed_of(&table->rows[choice.row]);
    choice.found = true;
    table->rows[choice.row].next_piece++;
    return choice;
}
