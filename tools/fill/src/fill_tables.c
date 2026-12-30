#include "tools/fill/fill_tables.h"

#include <stdbool.h>
#include <string.h>

enum { HUNDRED = 100 };

static const fill_list *const lists[] = {&fill_venue, &fill_money, &fill_trade, &fill_posting, &fill_house,
                                       &fill_others};

const fill_table *fill_table_at(size_t index) {
    for (size_t list = 0; list < sizeof lists / sizeof lists[0]; list++) {
        if (index < lists[list]->count) return &lists[list]->tables[index];
        index -= lists[list]->count;
    }
    return NULL;
}

static bool place_used(const unsigned char *place, uint32_t bytes) {
    for (uint32_t index = 0; index < bytes; index++) {
        if (place[index] != 0) return true;
    }
    return false;
}

uint32_t fill_places(const fill_table *table) {
    return table->kind == FILL_PLACES ? table->room / table->entry_bytes : table->room;
}

uint32_t fill_used(const fill_table *table, const void *state) {
    const unsigned char *bytes = (const unsigned char *)state + table->start;
    uint32_t used = 0;
    if (table->kind == FILL_COUNTED) return table->count(state);
    if (table->kind != FILL_PLACES) {
        memcpy(&used, bytes, sizeof used);
        return used;
    }
    for (uint32_t place = 0; place < fill_places(table); place++) {
        used += place_used(bytes + (size_t)place * table->entry_bytes, table->entry_bytes) ? 1u : 0u;
    }
    return used;
}

uint32_t fill_percent(const fill_table *table, uint32_t used) {
    uint32_t places = fill_places(table);
    if (places == 0) return 0;
    return (uint32_t)((uint64_t)used * HUNDRED / places);
}
