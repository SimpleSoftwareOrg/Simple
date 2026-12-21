#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#include "lib/drv/rootserve/rootserve.h"

bool root_loop_init(const root_crew *crew) {
    root_memory *memory = crew->memory;
    root_wiring *wiring = &memory->wiring;
    uint8_t count = 0;
    const root_driver_spec *drivers = root_active_drivers(memory, &count);
    drvloop_config config = {.host = &memory->host, .mono = crew->world->mono, .drivers = wiring->drivers,
                             .bindings = wiring->bindings, .driver_count = count,
                             .binding_count = wiring->binding_count};
    if (count > DRVLOOP_DRIVERS) return false;
    for (uint8_t index = 0; index < count; index++) {
        const root_driver_spec *spec = &drivers[index];
        if (spec->slot >= count || spec->port == NULL) return false;
        wiring->drivers[spec->slot] = spec->port(crew);
    }
    return drvloop_init(&memory->loop, &config);
}
