#include "apps/club/clubd/press_ends/press_ends_wait.h"

#include <string.h>

static uint64_t wait_clock(const press_ends_desk *desk) {
    const ports_clock_t *mono = &desk->ports->mono;
    return mono->ops->now_ms(mono->ctx);
}

static bool wait_put(char *place, size_t room, core_str_t *text) {
    if (text->len > room) return false;
    if (text->len > 0 && text->ptr != place) memcpy(place, text->ptr, text->len);
    text->ptr = place;
    return true;
}

bool press_ends_keep(press_ends_kept *kept, const pageserve_ask *ask) {
    pageserve_ask own = *ask;
    if (!wait_put(kept->address, sizeof kept->address, &own.address)) return false;
    if (!wait_put(kept->from, sizeof kept->from, &own.from)) return false;
    if (!wait_put(kept->holds, sizeof kept->holds, &own.holds)) return false;
    if (!wait_put(kept->was, sizeof kept->was, &own.was)) return false;
    if (!wait_put(kept->email, sizeof kept->email, &own.email)) return false;
    kept->ask = own;
    return true;
}

static bool wait_is_open(const press_ends_desk *desk, const pageserve_ask *ask) {
    return press_ends_is_open(clubd_press_desk_book(desk->press), ask->person.number, ask->was);
}

static uint32_t wait_count(press_ends_room *room, uint32_t person) {
    uint32_t count = 0;
    for (uint32_t place = 0; place < PAGESERVE_CONNECTIONS; place++) {
        press_ends_kept *kept = &room->places[place];
        if (kept->until_ms != 0 && kept->ask.person.number == person) press_ends_let_go(kept);
        count += kept->until_ms == 0 ? 0u : 1u;
    }
    return count;
}

bool press_ends_wait(press_ends_room *room, uint32_t place, const press_ends_desk *desk, const pageserve_ask *ask) {
    press_ends_kept *kept = &room->places[place];
    if (desk->ports == NULL || ask->person.standing != PAGESERVE_KNOWN || !wait_is_open(desk, ask)) return false;
    if (wait_count(room, ask->person.number) >= PRESS_ENDS_WAITERS || !press_ends_keep(kept, ask)) return false;
    kept->until_ms = wait_clock(desk) + PRESS_ENDS_WAIT_MS;
    return true;
}

bool press_ends_still_waits(press_ends_kept *kept, const press_ends_desk *desk) {
    const ports_wall_t *wall = &desk->ports->wall;
    ports_wall_time_t now;
    if (wait_clock(desk) < kept->until_ms && wait_is_open(desk, &kept->ask)) return true;
    press_ends_let_go(kept);
    if (wall->ops->now_utc(wall->ctx, &now) == PORTS_WALL_OK) kept->ask.now_utc = now.sec;
    return false;
}

void press_ends_let_go(press_ends_kept *kept) {
    kept->until_ms = 0;
}
