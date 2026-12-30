#include "apps/club/clubd/figures/src/clubd_figures_internal.h"
#include "lib/base/core/narrow.h"

enum { PERCENT_WHOLE = 100 };

static const int64_t MICROS = 1000000;

static bool known_percent(const watchrules_table *table, int32_t *percent) {
    if (!table->percent.known || table->percent.value < 0) return false;
    *percent = (int32_t)core_at_most_u32((uint64_t)table->percent.value, PERCENT_WHOLE);
    return true;
}

static void keep_table(clubd_figures *held, const clubd_watch_rooms *rooms, uint32_t place, int32_t percent) {
    system_card_table *rows = held->facts.tables;
    uint32_t rank = 0;
    while (rank < held->facts.table_count && rows[rank].percent >= percent) rank++;
    if (rank == SYSTEM_CARD_TABLES) return;
    if (held->facts.table_count < SYSTEM_CARD_TABLES) held->facts.table_count++;
    for (uint32_t behind = held->facts.table_count - 1u; behind > rank; behind--) rows[behind] = rows[behind - 1u];
    rows[rank] = (system_card_table){.name = rooms->tables[place].name, .used = rooms->used[place], .places = rooms->places[place], .percent = percent};
}

static bool room_is_counted(const clubd_watch_rooms *rooms) {
    return rooms != NULL && rooms->count > 0 && rooms->counted_us > 0;
}

static uint32_t record_table(clubd_figures *held, const clubd_watch_rooms *rooms, uint32_t place) {
    int32_t percent = SYSTEM_CARD_NOT_KNOWN;
    if (known_percent(&rooms->tables[place], &percent)) {
        if (percent >= CLUBD_FIGURES_FULL_PERCENT) keep_table(held, rooms, place, percent);
        return 1u;
    }
    if (rooms->tables[place].name.len > 0) keep_table(held, rooms, place, SYSTEM_CARD_NOT_KNOWN);
    return 0u;
}

void clubd_figures_tables(clubd_figures *held, const clubd_figures_ask *ask) {
    const clubd_watch_rooms *rooms = ask->rooms;
    uint32_t counted = 0;
    if (!room_is_counted(rooms)) return;
    for (uint32_t place = 0; place < rooms->count && place < CLUBD_WATCH_TABLES; place++) {
        counted += record_table(held, rooms, place);
    }
    if (counted == 0 && held->facts.table_count == 0) return;
    held->facts.counted_utc = rooms->counted_us / MICROS;
    held->facts.tables_counted = counted;
}
