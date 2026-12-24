#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#include "lib/drv/rootserve/rootserve.h"

static const char *const DRIVER_NAMES[] = {
    [ROOT_DRIVER_SOCKET] = "socket",
    [ROOT_DRIVER_HTTPS] = "https",
    [ROOT_DRIVER_BLOBS] = "blobs",
    [ROOT_DRIVER_CONSOLE] = "console",
    [ROOT_DRIVER_CLOCK] = "clock",
    [ROOT_DRIVER_DROP] = "drop",
    [ROOT_DRIVER_MEDIA] = "media",
    [ROOT_DRIVER_EXPORTS] = "exports",
    [ROOT_DRIVER_HOOKS] = "hooks",
    [ROOT_DRIVER_KEYS] = "keys",
    [ROOT_DRIVER_PAGES] = "pages",
};

static uint8_t driver_id_at(const root_memory *memory, uint8_t slot) {
    uint8_t count = 0;
    const root_driver_spec *drivers = root_active_drivers(memory, &count);
    for (uint8_t index = 0; index < count; index++) {
        if (drivers[index].slot == slot) return drivers[index].driver_id;
    }
    return 0;
}

static void put_slow_driver(core_buf_t *line, uint8_t driver_id) {
    if (driver_id < sizeof DRIVER_NAMES / sizeof DRIVER_NAMES[0] && DRIVER_NAMES[driver_id] != NULL) {
        root_line_put(line, DRIVER_NAMES[driver_id]);
        return;
    }
    root_line_put(line, "driver-");
    core_buf_put_u64(line, driver_id);
}

static void say_slow_turn(void *context, uint8_t slot, uint32_t millis) {
    const root_crew *crew = context;
    core_buf_t line;
    root_line_open(crew, &line);
    root_line_put(&line, "slow turn: ");
    put_slow_driver(&line, driver_id_at(crew->memory, slot));
    root_line_put(&line, " ");
    core_buf_put_u64(&line, millis);
    root_line_put(&line, " ms");
    root_line_say(crew, &line, false);
}

bool root_loop_init(const root_crew *crew) {
    root_memory *memory = crew->memory;
    root_wiring *wiring = &memory->wiring;
    uint8_t count = 0;
    const root_driver_spec *drivers = root_active_drivers(memory, &count);
    drvloop_config config = {.host = &memory->host, .mono = crew->world->mono, .drivers = wiring->drivers,
                             .bindings = wiring->bindings, .driver_count = count,
                             .binding_count = wiring->binding_count};
    drvloop_slow_port slow = {.context = &memory->crew, .say = say_slow_turn};
    if (count > DRVLOOP_DRIVERS) return false;
    for (uint8_t index = 0; index < count; index++) {
        const root_driver_spec *spec = &drivers[index];
        if (spec->slot >= count || spec->port == NULL) return false;
        wiring->drivers[spec->slot] = spec->port(crew);
    }
    memory->crew = *crew;
    return drvloop_init(&memory->loop, &config) && drvloop_tell_slow(&memory->loop, &slow);
}
