#include <string.h>

#include "apps/club/clubd/watch/clubd_watch.h"
#include "lib/base/core/buf.h"
#include "tools/fill/fill_tables.h"

static const int64_t MICROS = 1000000;
static const int64_t ROUND_US = CLUBD_WATCH_ROUND_S * MICROS;

_Static_assert(_Alignof(clubd_watch_rooms) <= ROOT_WATCH_ROOM_ALIGN, "the room of the watch is aligned less");

static uint16_t system_named(const ev_application *application, const char *name) {
    for (uint16_t system = 0; system < application->system_count; system++) {
        if (strcmp(application->systems[system]->name, name) == 0) return system;
    }
    return EVHOST_NONE;
}

static const void *state_of(const evhost *host, const fill_table *table) {
    const uint16_t system = system_named(host->plan.application, table->system);
    const uint16_t selector = system == EVHOST_NONE ? EVHOST_NONE : evhost_selector(host, system, table->state);
    uint32_t bytes = 0;
    const void *state = selector == EVHOST_NONE ? NULL : evhost_state(host, system, selector, &bytes);
    return bytes == table->state_bytes ? state : NULL;
}

static core_str_t name_of(clubd_watch_rooms *rooms, uint32_t place, const fill_table *table) {
    core_buf_t name;
    if (!core_buf_init(&name, rooms->names[place], sizeof rooms->names[place])) return (core_str_t){NULL, 0};
    core_buf_put_str(&name, core_str_from_cstr(table->state));
    core_buf_put_char(&name, ' ');
    core_buf_put_str(&name, core_str_from_cstr(table->table));
    return core_buf_overflow(&name) ? (core_str_t){NULL, 0} : core_buf_str(&name);
}

static uint32_t count_one(clubd_watch_rooms *rooms, const evhost *host, const fill_table *table) {
    const void *state = state_of(host, table);
    const uint32_t place = rooms->next;
    if (state == NULL || table->kind == FILL_LOST || place >= CLUBD_WATCH_TABLES) return 1;
    rooms->used[place] = fill_used(table, state);
    rooms->places[place] = fill_places(table);
    rooms->tables[place] = (watchrules_table){.name = name_of(rooms, place, table), .percent = watchrules_known(fill_percent(table, rooms->used[place]))};
    return table->kind == FILL_PLACES ? table->room : 1;
}

static core_str_t group_of(core_str_t name) {
    const char *space = name.len == 0 ? NULL : memchr(name.ptr, ' ', name.len);
    const char *dot = space == NULL ? NULL : memchr(space, '.', name.len - (size_t)(space - name.ptr));
    return dot == NULL ? name : (core_str_t){.ptr = name.ptr, .len = (size_t)(dot - name.ptr)};
}

static void group_one(clubd_watch_rooms *rooms, const watchrules_table *table) {
    const core_str_t group = group_of(table->name);
    uint32_t place = 0;
    while (place < rooms->group_count && !core_str_eq(rooms->groups[place].name, group)) place++;
    if (place == rooms->group_count) {
        rooms->groups[place] = (watchrules_table){.name = group, .percent = table->percent};
        rooms->group_count++;
        return;
    }
    if (table->percent.value > rooms->groups[place].percent.value) rooms->groups[place].percent = table->percent;
}

static void round_ends(clubd_watch_rooms *rooms, int64_t now_us) {
    rooms->count = rooms->next;
    rooms->counted_us = now_us;
    rooms->next = 0;
    rooms->group_count = 0;
    for (uint32_t place = 0; place < rooms->count; place++) {
        if (rooms->tables[place].name.len > 0) group_one(rooms, &rooms->tables[place]);
    }
}

static bool round_waits(clubd_watch_rooms *rooms, int64_t now_us) {
    if (rooms->next > 0) return false;
    if (rooms->began_us > 0 && now_us >= rooms->began_us && now_us - rooms->began_us < ROUND_US) return true;
    rooms->began_us = now_us;
    return false;
}

void clubd_watch_piece(void *room, const evhost *host, int64_t now_us) {
    clubd_watch_rooms *rooms = room;
    uint32_t bytes = 0;
    if (round_waits(rooms, now_us)) return;
    while (bytes < CLUBD_WATCH_PIECE_BYTES) {
        const fill_table *table = fill_table_at(rooms->next);
        if (table == NULL || rooms->next >= CLUBD_WATCH_TABLES) {
            round_ends(rooms, now_us);
            return;
        }
        bytes += count_one(rooms, host, table);
        rooms->next++;
    }
}
