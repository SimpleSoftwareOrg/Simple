#include <stddef.h>
#include <stdint.h>

#include "lib/ds/scorebook/scorebook.h"

enum { RANK_PARTS = 9, RANK_WHOLE = 10 };

static uint32_t priced_up_to(const scorebook_cell *cell, uint64_t most) {
    uint32_t count = 0;
    for (uint32_t slot = 0; slot < cell->count; slot++) {
        count += cell->pieces[slot].price != 0 && cell->pieces[slot].price <= most ? 1u : 0u;
    }
    return count;
}

static uint64_t ninth_of_ten(const scorebook_cell *cell, uint32_t known) {
    uint32_t rank = (RANK_PARTS * known + RANK_WHOLE - 1) / RANK_WHOLE;
    uint64_t found = UINT64_MAX;
    for (uint32_t slot = 0; slot < cell->count; slot++) {
        uint64_t price = cell->pieces[slot].price;
        if (price != 0 && price < found && priced_up_to(cell, price) >= rank) found = price;
    }
    return found;
}

static uint64_t highest_in(const scorebook_cell *cell) {
    uint64_t highest = 0;
    for (uint32_t slot = 0; slot < cell->count; slot++) {
        if (cell->pieces[slot].price > highest) highest = cell->pieces[slot].price;
    }
    return highest;
}

scorebook_price scorebook_expect(const scorebook_cell *cells, uint32_t capacity, const scorebook_key *key) {
    const scorebook_cell *cell = scorebook_find(cells, capacity, key);
    uint32_t known = cell == NULL ? 0 : priced_up_to(cell, UINT64_MAX);
    uint64_t highest = 0;
    if (known >= SCOREBOOK_PRICES_ENOUGH) return (scorebook_price){ninth_of_ten(cell, known), SCOREBOOK_FROM_CELL};
    for (uint32_t place = 0; place < capacity; place++) {
        uint64_t price = cells[place].key.job == key->job ? highest_in(&cells[place]) : 0;
        if (price > highest) highest = price;
    }
    return (scorebook_price){highest, highest == 0 ? SCOREBOOK_FROM_NOTHING : SCOREBOOK_FROM_JOB};
}
