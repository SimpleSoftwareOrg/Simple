#include "apps/club/clubd/figures/src/clubd_figures_internal.h"

static const int64_t MICROS = 1000000;

static void keep_table(clubd_figures *held, const clubd_watch_rooms *rooms, uint32_t place) {
    system_card_table *rows = held->facts.tables;
    const uint32_t percent = rooms->tables[place].percent;
    uint32_t at = 0;
    while (at < held->facts.table_count && rows[at].percent >= percent) at++;
    if (at == SYSTEM_CARD_TABLES) return;
    if (held->facts.table_count < SYSTEM_CARD_TABLES) held->facts.table_count++;
    for (uint32_t behind = held->facts.table_count - 1u; behind > at; behind--) rows[behind] = rows[behind - 1u];
    rows[at] = (system_card_table){.name = rooms->tables[place].name, .used = rooms->used[place], .places = rooms->places[place], .percent = percent};
}

void clubd_figures_tables(clubd_figures *held, const clubd_figures_ask *ask) {
    const clubd_watch_rooms *rooms = ask->rooms;
    if (rooms == NULL || rooms->count == 0) return;
    held->facts.counted_utc = rooms->counted_us / MICROS;
    held->facts.tables_counted = rooms->count;
    for (uint32_t place = 0; place < rooms->count && place < CLUBD_WATCH_TABLES; place++) {
        if (rooms->tables[place].percent >= CLUBD_FIGURES_FULL_PERCENT) keep_table(held, rooms, place);
    }
}
