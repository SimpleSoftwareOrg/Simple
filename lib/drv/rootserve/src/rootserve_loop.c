#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#include "lib/drv/rootserve/rootserve.h"

static drv idle_unless(bool used, drv driver) {
    return used ? driver : root_idle_driver();
}

bool root_loop_init(const root_crew *crew) {
    root_memory *memory = crew->memory;
    root_wiring *wiring = &memory->wiring;
    drvloop_config config = {.host = &memory->host, .mono = crew->world->mono, .drivers = wiring->drivers,
                             .bindings = wiring->bindings, .driver_count = ROOT_SLOTS,
                             .binding_count = wiring->binding_count};
    root_console_init(&memory->console, crew->world);
    wiring->drivers[ROOT_SLOT_CLOCK] = drvclock_driver(&memory->clock);
    wiring->drivers[ROOT_SLOT_CONSOLE] = root_console_driver(&memory->console);
    wiring->drivers[ROOT_SLOT_BLOBS] = idle_unless(wiring->store_count > 0, blobs_driver(&memory->stores));
    wiring->drivers[ROOT_SLOT_HTTPS] = idle_unless(wiring->call_count > 0, https_driver(&memory->calls));
    wiring->drivers[ROOT_SLOT_SOCKET] = sock_driver(&memory->sockets);
    wiring->drivers[ROOT_SLOT_DROP] = root_drop_driver(&memory->dropped);
    wiring->drivers[ROOT_SLOT_MEDIA] = idle_unless(memory->media.server.config.host != NULL, mserve_driver(&memory->media.server));
    wiring->drivers[ROOT_SLOT_EXPORTS] = idle_unless(root_exports_bound(wiring), exports_driver(&memory->media.maker));
    return drvloop_init(&memory->loop, &config);
}
