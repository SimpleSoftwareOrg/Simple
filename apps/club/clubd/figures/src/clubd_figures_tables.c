#include "apps/club/clubd/figures/src/clubd_figures_internal.h"
#include "lib/base/core/narrow.h"

enum { PERCENT_WHOLE = 100 };

static const int64_t MICROS = 1000000;

static uint32_t percent_of(const watchrules_table *table) { return table->percent.known ? core_at_most_u32((uint64_t)table->percent.value, PERCENT_WHOLE) : 0; }

static void keep_table(clubd_figures *held, const clubd_watch_rooms *rooms, uint32_t place) {
    system_card_table *rows = held->facts.tables;
    const uint32_t percent = percent_of(&rooms->tables[place]);
    uint32_t rank = 0;
    while (rank < held->facts.table_count && rows[rank].percent >= percent) rank++;
    if (rank == SYSTEM_CARD_TABLES) return;
    if (held->facts.table_count < SYSTEM_CARD_TABLES) held->facts.table_count++;
    for (uint32_t behind = held->facts.table_count - 1u; behind > rank; behind--) rows[behind] = rows[behind - 1u];
    rows[rank] = (system_card_table){.name = rooms->tables[place].name, .used = rooms->used[place], .places = rooms->places[place], .percent = percent};
}

void clubd_figures_tables(clubd_figures *held, const clubd_figures_ask *ask) {
    const clubd_watch_rooms *rooms = ask->rooms;
    if (rooms == NULL || rooms->count == 0) return;
    held->facts.counted_utc = rooms->counted_us / MICROS;
    held->facts.tables_counted = rooms->count;
    for (uint32_t place = 0; place < rooms->count && place < CLUBD_WATCH_TABLES; place++) {
        if (percent_of(&rooms->tables[place]) >= CLUBD_FIGURES_FULL_PERCENT) keep_table(held, rooms, place);
    }
}
