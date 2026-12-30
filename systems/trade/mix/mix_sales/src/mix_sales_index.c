#include "systems/trade/mix/mix_sales/src/mix_sales_part.h"

enum { INDEX_MASK = MIX_SALES_INDEX - 1, HASH_SHIFT = 15 };

static const uint32_t golden_ratio = 2654435761u;

static uint32_t home_of(uint32_t receipt) {
    return (receipt * golden_ratio) >> HASH_SHIFT;
}

static uint32_t after(uint32_t place) {
    return (place + 1u) & INDEX_MASK;
}

uint32_t mix_sales_find(const mix_sales_book *book, uint32_t receipt) {
    uint32_t place = home_of(receipt);
    for (uint32_t probe = 0; probe < MIX_SALES_INDEX && book->index[place] != 0; probe++) {
        if (book->rows[book->index[place] - 1u].receipt == receipt) return book->index[place];
        place = after(place);
    }
    return 0;
}

void mix_sales_index_put(mix_sales_book *book, uint32_t receipt, uint32_t row) {
    uint32_t place = home_of(receipt);
    for (uint32_t probe = 0; probe < MIX_SALES_INDEX; probe++) {
        if (book->index[place] == 0) {
            book->index[place] = row + 1u;
            return;
        }
        place = after(place);
    }
}

static bool stays(uint32_t hole, uint32_t home, uint32_t place) {
    if (hole <= place) return hole < home && home <= place;
    return hole < home || home <= place;
}

static uint32_t place_of(const mix_sales_book *book, uint32_t receipt) {
    uint32_t place = home_of(receipt);
    for (uint32_t probe = 0; probe < MIX_SALES_INDEX && book->index[place] != 0; probe++) {
        if (book->rows[book->index[place] - 1u].receipt == receipt) return place;
        place = after(place);
    }
    return MIX_SALES_INDEX;
}

void mix_sales_index_drop(mix_sales_book *book, uint32_t receipt) {
    uint32_t hole = place_of(book, receipt);
    uint32_t place;
    if (hole >= MIX_SALES_INDEX) return;
    book->index[hole] = 0;
    place = after(hole);
    for (uint32_t probe = 0; probe < MIX_SALES_INDEX && book->index[place] != 0; probe++) {
        uint32_t home = home_of(book->rows[book->index[place] - 1u].receipt);
        if (!stays(hole, home, place)) {
            book->index[hole] = book->index[place];
            book->index[place] = 0;
            hole = place;
        }
        place = after(place);
    }
}
