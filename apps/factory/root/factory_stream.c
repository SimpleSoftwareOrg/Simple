#include "apps/factory/root/factory_stream.h"

#include <string.h>

#include "apps/factory/app/factory_app.h"
#include "apps/factory/root/factory_procs.h"
#include "systems/factory_work/screen/catalog/screen_catalog.h"

static const char FACTORY_STREAM_FILE[] = "/ui.sock";
static const char FACTORY_STREAM_FAILURE[] = "factory: the ui socket did not open; --dir must be an absolute path of at most 90 bytes";

root_driver_spec factory_drivers[FACTORY_DRIVERS];

static uistream factory_stream;
static char factory_stream_path[ROOT_PATH_BYTES];
static const punix_sys_t *factory_stream_sys = &punix_sys_libc;
static void *factory_stream_ctx;

void factory_stream_use(const punix_sys_t *sys, void *sys_ctx) {
    factory_stream_sys = sys;
    factory_stream_ctx = sys_ctx;
}

static bool factory_stream_start(const root_crew *crew) {
    uistream_config config = {
        .host = &crew->memory->host, .mono = crew->world->mono, .sys = factory_stream_sys,
        .sys_ctx = factory_stream_ctx, .path = factory_stream_path, .mode = FACTORY_STREAM_MODE,
        .selector = "run.screen", .screens = factory_screens_port(),
        .kinds = {.system = FACTORY_TASK, .opened = SCREEN_UI_OPENED, .action = SCREEN_UI_ACTION,
                  .closed = SCREEN_UI_CLOSED}};
    if (!root_path_with(factory_stream_path, crew->memory->args.dir, FACTORY_STREAM_FILE)) return false;
    if (!factory_screens_ready(&crew->memory->host)) return false;
    return uistream_init(&factory_stream, &config);
}

static drv factory_stream_port(const root_crew *crew) {
    (void)crew;
    return uistream_driver(&factory_stream);
}

static bool factory_stream_wire(root_wiring *wiring, const ev_system *system, const root_wish *wish) {
    (void)wiring;
    (void)system;
    (void)wish;
    return false;
}

static const drv_inlet *factory_stream_inlet(const root_memory *memory) {
    (void)memory;
    return uistream_inlet(&factory_stream);
}

enum { FACTORY_OWN_DRIVERS = 2 };

bool factory_drivers_ready(void) {
    uint8_t base_count = 0;
    const root_driver_spec *base = root_default_drivers(&base_count);
    memset(factory_drivers, 0, sizeof factory_drivers);
    if (base == NULL || base_count + FACTORY_OWN_DRIVERS != FACTORY_DRIVERS) return false;
    memcpy(factory_drivers, base, base_count * sizeof base[0]);
    for (uint8_t index = 0; index < base_count; index++) {
        if (factory_drivers[index].driver_id == ROOT_DRIVER_SOCKET) factory_drivers[index].slot = FACTORY_SOCKET_SLOT;
    }
    factory_drivers[base_count] = (root_driver_spec){.driver_id = FACTORY_STREAM_ID, .slot = FACTORY_STREAM_SLOT,
                                                     .failure = FACTORY_STREAM_FAILURE, .start = factory_stream_start,
                                                     .port = factory_stream_port, .wire = factory_stream_wire,
                                                     .inlet = factory_stream_inlet};
    factory_drivers[base_count + 1u] = factory_procs_row();
    return true;
}
