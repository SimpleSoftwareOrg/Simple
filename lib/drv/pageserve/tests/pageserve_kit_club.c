#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>
#include <string.h>

#include "lib/base/core/parse.h"
#include "lib/drv/pageserve/tests/pageserve_kit.h"
#include "lib/sim/testfit/testfit.h"

pageserve_kit_club pageserve_kit_asked;

static const char LOOK_LINE[] = "{\"at\":\"/\"}\n";

static bool pageserve_kit_keep(core_str_t text, char *room, size_t capacity) {
    if (text.len >= capacity) return false;
    memset(room, 0, capacity);
    if (text.len > 0) memcpy(room, text.ptr, text.len);
    return true;
}

static pageserve_person pageserve_kit_person(void *context, core_str_t email) {
    pageserve_kit_club *club = context;
    pageserve_person person = club->person;
    static const size_t digits_at = sizeof "caller" - 1u;
    uint64_t number = 0;
    club->persons++;
    if (person.number != 0 || person.standing == PAGESERVE_NOBODY || email.len < digits_at + 2u) return person;
    if (core_parse_u64((core_str_t){.ptr = email.ptr + digits_at, .len = 2}, &number)) person.number = testfit_u32(number);
    return person;
}

static bool pageserve_kit_begin(void *context, const pageserve_ask *ask) {
    pageserve_kit_club *club = context;
    club->begins++;
    club->places[club->place] = (pageserve_kit_place){0};
    club->ask = *ask;
    if (!pageserve_kit_keep(ask->address, club->address, sizeof club->address)) return false;
    if (!pageserve_kit_keep(ask->from, club->from, sizeof club->from)) return false;
    if (!pageserve_kit_keep(ask->holds, club->holds, sizeof club->holds)) return false;
    if (!pageserve_kit_keep(ask->email, club->email, sizeof club->email)) return false;
    return pageserve_kit_keep(ask->address, club->places[club->place].address, sizeof club->address) && !club->refuses;
}

static pageserve_person pageserve_kit_person(void *context, core_str_t email);
static bool pageserve_kit_begin(void *context, const pageserve_ask *ask);
static pageserve_step pageserve_kit_step(void *context, core_buf_t *lines);
static void pageserve_kit_drop(void *context);
static core_str_t pageserve_kit_page_name(void *context);
static pageserve_read pageserve_kit_slowest_read(void *context);

static void pageserve_kit_turn_to(void *context, uint32_t place) {
    pageserve_kit_club *club = context;
    club->place = place;
    club->turned++;
}

static const pageserve_asks_ops pageserve_kit_placed_ops = {
    .person = pageserve_kit_person,
    .begin = pageserve_kit_begin,
    .step = pageserve_kit_step,
    .drop = pageserve_kit_drop,
    .page_name = pageserve_kit_page_name,
    .slowest_read = pageserve_kit_slowest_read,
    .turn_to = pageserve_kit_turn_to,
};

void pageserve_kit_open_places(uint32_t places) {
    pageserve_kit_driver.config.asks.ops = &pageserve_kit_placed_ops;
    pageserve_kit_driver.config.asks.places = places;
}

static bool pageserve_kit_slow(pageserve_kit_club *club, pageserve_kit_place *place) {
    if (place->address[1] != 's' || place->waits >= club->slow_steps) return false;
    place->waits++;
    return true;
}

static pageserve_step pageserve_kit_step(void *context, core_buf_t *lines) {
    pageserve_kit_club *club = context;
    pageserve_kit_place *place = &club->places[club->place];
    club->steps++;
    if (club->order_len + 1u < sizeof club->order) {
        club->order[club->order_len] = place->address[1];
        club->order_len++;
    }
    pageserve_kit_wait(club->step_ms);
    for (size_t count = 0; count < club->step_bytes; count++) core_buf_put_char(lines, 'x');
    if (pageserve_kit_slow(club, place)) return PAGESERVE_WAITS;
    place->steps++;
    if (place->steps < club->steps_needed) return PAGESERVE_MORE;
    if (club->step_bytes == 0 && club->ends == PAGESERVE_DONE) core_buf_put_str(lines, core_str_from_cstr(LOOK_LINE));
    return club->ends;
}

static void pageserve_kit_drop(void *context) {
    pageserve_kit_club *club = context;
    club->drops++;
    club->dropped = club->place;
}

static core_str_t pageserve_kit_page_name(void *context) {
    const pageserve_kit_club *club = context;
    return core_str_from_cstr(club->page);
}

static pageserve_read pageserve_kit_slowest_read(void *context) {
    const pageserve_kit_club *club = context;
    return club->read;
}

static const pageserve_asks_ops pageserve_kit_asks_ops = {
    .person = pageserve_kit_person,
    .begin = pageserve_kit_begin,
    .step = pageserve_kit_step,
    .drop = pageserve_kit_drop,
    .page_name = pageserve_kit_page_name,
    .slowest_read = pageserve_kit_slowest_read,
};

pageserve_asks pageserve_kit_asks(void) {
    return (pageserve_asks){.context = &pageserve_kit_asked, .ops = &pageserve_kit_asks_ops};
}

void pageserve_kit_asks_reset(void) {
    memset(&pageserve_kit_asked, 0, sizeof pageserve_kit_asked);
    pageserve_kit_asked.person.standing = PAGESERVE_KNOWN;
    pageserve_kit_asked.steps_needed = 1;
    pageserve_kit_asked.ends = PAGESERVE_DONE;
    pageserve_kit_asked.page = "tonight";
    pageserve_kit_asked.read.name = core_str_from_cstr("calendar.night");
}
