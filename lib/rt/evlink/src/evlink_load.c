#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#include "lib/rt/evlink/src/evlink_internal.h"

bool evlink_place_fits(uint64_t place) {
    return place >= EVLINK_FIRST_RECORD && place % EVLINK_ALIGN == 0;
}

static bool places_sound(const evlink *links) {
    const uint64_t places[] = {links->import_end, links->opened_at, links->last_step_group};
    uint32_t index;
    for (index = 0; index < sizeof places / sizeof places[0]; index++) {
        if (places[index] != 0 && !evlink_place_fits(places[index])) return false;
    }
    return (links->starts != 0) == (links->opened_at != 0);
}

static bool head_sound(const evlink *links, const evlink_saved *saved) {
    if (saved->version != EVLINK_SAVED_VERSION || saved->import_state > EVLINK_IMPORT_ENDED || saved->stepped > 1u) {
        return false;
    }
    if (links->listed > EV_MAX_SYSTEMS || (links->starts == 0 && links->listed != 0)) return false;
    if ((links->import_end != 0) != (saved->import_state == EVLINK_IMPORT_ENDED)) return false;
    return saved->stepped == 0 || links->last_step_group != 0;
}

static void read_head(evlink *links, evlink_reader *reader, evlink_saved *saved) {
    saved->version = evlink_read16(reader);
    evlink_read_zero(reader, EVLINK_SAVED_VERSION_ZERO_BYTES);
    saved->systems = evlink_read16(reader);
    saved->build_routes = evlink_read16(reader);
    saved->routes = evlink_read16(reader);
    saved->ahead = evlink_read16(reader);
    links->listed = evlink_read16(reader);
    links->unsafe = evlink_read16(reader);
    saved->import_state = evlink_read16(reader);
    saved->stepped = evlink_read16(reader);
    evlink_read_zero(reader, EVLINK_SAVED_ZERO_BYTES);
    links->starts = evlink_read64(reader);
    links->import_end = evlink_read64(reader);
    links->opened_at = evlink_read64(reader);
    links->last_step_group = evlink_read64(reader);
}

static evlink_rc load_parts(evlink *links, evlink_reader *reader, const evlink_saved *saved) {
    evlink_rc result = evlink_load_systems(links, reader);
    if (result == EVLINK_OK) result = evlink_load_future(links, reader);
    if (result == EVLINK_OK) result = evlink_load_places(links, reader);
    if (result == EVLINK_OK) result = evlink_load_outlets(links, reader);
    if (result == EVLINK_OK) result = evlink_load_ahead(links, reader, saved);
    if (result == EVLINK_OK) result = evlink_load_routes(links, reader, saved);
    if (result == EVLINK_OK) result = evlink_load_notes(links, reader);
    if (result == EVLINK_OK && !evlink_read_done(reader)) result = EVLINK_CORRUPT;
    return result;
}

static evlink_rc load_all(evlink *links, evlink_reader *reader) {
    evlink_saved saved;
    read_head(links, reader, &saved);
    if (reader->broken || !head_sound(links, &saved) || !places_sound(links)) return EVLINK_CORRUPT;
    if (saved.import_state > EVLINK_IMPORT_ENDED) return EVLINK_CORRUPT;
    links->opened = links->starts > 0;
    links->stepped_since_open = saved.stepped == 1u;
    links->import_state = saved.import_state & UINT8_MAX;
    if (saved.systems != evlink_system_total(links)) return EVLINK_SYSTEMS;
    return load_parts(links, reader, &saved);
}

evlink_rc evlink_load(evlink *links, const unsigned char *bytes, uint32_t count) {
    evlink_reader reader = evlink_reader_of(bytes, count);
    evlink_args args;
    evlink_rc result;
    if (links == NULL || bytes == NULL || links->args.replay) return EVLINK_ARG;
    args = links->args;
    if (!evlink_init(links, &args)) return EVLINK_ARG;
    result = load_all(links, &reader);
    if (result == EVLINK_OK) return EVLINK_OK;
    return evlink_init(links, &args) ? result : EVLINK_ARG;
}
