#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#include "lib/drv/rootserve/rootserve.h"
#include "lib/drv/rootstore/rootstore.h"
#include "lib/mod/endpoints/catalog/endpoints_catalog.h"

const signin_store *root_keys_of(void *context) {
    root_memory *memory = context;
    return root_state_named(memory, memory->access.keys_selector, sizeof(signin_store));
}

static const signin_pace *pace_of(void *context) {
    root_memory *memory = context;
    if (memory->access.pace_selector == NULL) return NULL;
    return root_state_named(memory, memory->access.pace_selector, sizeof(signin_pace));
}

static const endpoints_rows *rows_of(void *context) {
    root_memory *memory = context;
    const endpoints_state *table = root_state_named(memory, memory->access.endpoints_selector, sizeof(endpoints_state));
    return table == NULL ? NULL : &table->rows;
}

static bool init_stores(const root_crew *crew) {
    root_memory *memory = crew->memory;
    blobs_config config = {.host = &memory->host, .files = memory->blob_files, .kinds = memory->wiring.stores,
                           .windows = &memory->windows, .keep_free_bytes = memory->push_mark,
                           .kind_count = memory->wiring.store_count};
    if (memory->wiring.store_count == 0 || blobs_init(&memory->stores, &config)) return true;
    if (memory->stores.inlet.host != NULL) memory->disk_failed = true;
    return false;
}

static void https_say(void *context, bool error, core_str_t text) {
    const root_crew *crew = context;
    core_buf_t line;
    root_line_open(crew, &line);
    core_buf_put_str(&line, text);
    root_line_say(crew, &line, error);
}

static bool init_calls(const root_crew *crew) {
    root_memory *memory = crew->memory;
    https_config config = {.host = &memory->host, .secrets = &memory->store, .blobs = &memory->stores,
                           .keystore = root_store_of(memory),
                           .mono = crew->world->mono, .wall = crew->world->wall, .kinds = memory->wiring.calls,
                           .kind_count = memory->wiring.call_count,
                           .identifiers = memory->identifiers, .identifier_count = memory->identifier_count,
                           .sink = {.context = &memory->crew, .say = https_say}};
    memory->crew = *crew;
    config.transport = root_counter_transport(&memory->counter, crew->world->transport);
    return memory->wiring.call_count == 0 || https_init(&memory->calls, &config);
}

static bool init_sockets(const root_crew *crew) {
    root_memory *memory = crew->memory;
    sock_config config = {.host = &memory->host, .listener = crew->world->listener, .mono = crew->world->mono,
                          .wall = crew->world->wall, .edge = memory->access.edge, .kinds = memory->wiring.sockets};
    config.edge.keys = root_keys_of;
    config.edge.keys_context = memory;
    config.edge.endpoints = rows_of;
    config.edge.endpoints_context = memory;
    config.pace = pace_of;
    config.pace_context = memory;
    return sock_init(&memory->sockets, &config);
}

static bool init_clock(const root_crew *crew) {
    root_memory *memory = crew->memory;
    drvclock_config config = {.host = &memory->host, .mono = crew->world->mono, .bindings = memory->wiring.clocks,
                              .binding_count = memory->wiring.tick_count};
    return drvclock_init(&memory->clock, &config);
}

static drv idle_unless(bool used, drv driver) {
    return used ? driver : root_idle_driver();
}

static drv clock_port(const root_crew *crew) {
    return drvclock_driver(&crew->memory->clock);
}

static drv console_port(const root_crew *crew) {
    root_console_init(&crew->memory->console, crew->world);
    return root_console_driver(&crew->memory->console);
}

static drv blobs_port(const root_crew *crew) {
    root_memory *memory = crew->memory;
    return idle_unless(memory->wiring.store_count > 0, blobs_driver(&memory->stores));
}

static drv https_port(const root_crew *crew) {
    root_memory *memory = crew->memory;
    return idle_unless(memory->wiring.call_count > 0, https_driver(&memory->calls));
}

static drv drop_port(const root_crew *crew) {
    return root_drop_driver(&crew->memory->dropped);
}

static drv media_port(const root_crew *crew) {
    root_memory *memory = crew->memory;
    return idle_unless(memory->media.server.config.host != NULL, mserve_driver(&memory->media.server));
}

static drv hooks_port(const root_crew *crew) {
    root_memory *memory = crew->memory;
    return idle_unless(memory->hooks.server.config.host != NULL, hookserve_driver(&memory->hooks.server));
}

static drv exports_port(const root_crew *crew) {
    root_memory *memory = crew->memory;
    return idle_unless(root_exports_bound(&memory->wiring), exports_driver(&memory->media.maker));
}

static drv socket_port(const root_crew *crew) {
    return sock_driver(&crew->memory->sockets);
}

static const drv_inlet *clock_inlet(const root_memory *memory) {
    return &memory->clock.inlet;
}

static const drv_inlet *socket_inlet(const root_memory *memory) {
    return &memory->sockets.inlet;
}

static const drv_inlet *https_inlet(const root_memory *memory) {
    return &memory->calls.inlet;
}

static const drv_inlet *blobs_inlet(const root_memory *memory) {
    return &memory->stores.inlet;
}

static const drv_inlet *exports_inlet(const root_memory *memory) {
    return &memory->media.maker.inlet;
}

enum { HOOK_DRIVER_SLOTS = 9, HOOK_DRIVER_SLOT = ROOT_SLOT_SOCKET, HOOK_SOCKET_SLOT = ROOT_SLOT_SOCKET + 1 };

static const root_driver_spec DEFAULT_DRIVERS[ROOT_SLOTS] = {
    {.driver_id = ROOT_DRIVER_BLOBS, .slot = ROOT_SLOT_BLOBS, .start = init_stores, .port = blobs_port,
     .wire = root_wire_store, .inlet = blobs_inlet, .failure = "cannot start: the blob driver did not initialise"},
    {.driver_id = ROOT_DRIVER_HTTPS, .slot = ROOT_SLOT_HTTPS, .takes_settle = true, .start = init_calls, .port = https_port,
     .wire = root_wire_call, .inlet = https_inlet, .failure = "cannot start: the HTTPS driver did not initialise"},
    {.driver_id = ROOT_DRIVER_SOCKET, .slot = ROOT_SLOT_SOCKET, .start = init_sockets, .port = socket_port,
     .wire = root_wire_socket, .inlet = socket_inlet, .failure = "cannot start: the socket driver did not initialise"},
    {.driver_id = ROOT_DRIVER_MEDIA, .slot = ROOT_SLOT_MEDIA, .start = root_media_init, .port = media_port,
     .wire = root_wire_media, .failure = "cannot start: the media driver did not initialise"},
    {.driver_id = ROOT_DRIVER_EXPORTS, .slot = ROOT_SLOT_EXPORTS, .start = root_exports_init, .port = exports_port,
     .wire = root_wire_exports, .inlet = exports_inlet, .failure = "cannot start: the export driver did not initialise"},
    {.driver_id = ROOT_DRIVER_CLOCK, .slot = ROOT_SLOT_CLOCK, .start = init_clock, .port = clock_port,
     .wire = root_wire_clock, .inlet = clock_inlet, .failure = "cannot start: the clock driver did not initialise"},
    {.driver_id = ROOT_DRIVER_CONSOLE, .slot = ROOT_SLOT_CONSOLE, .port = console_port, .wire = root_wire_console},
    {.driver_id = ROOT_DRIVER_DROP, .slot = ROOT_SLOT_DROP, .port = drop_port, .wire = root_wire_drop},
};

static const root_driver_spec HOOK_DRIVERS[HOOK_DRIVER_SLOTS] = {
    {.driver_id = ROOT_DRIVER_BLOBS, .slot = ROOT_SLOT_BLOBS, .start = init_stores, .port = blobs_port,
     .wire = root_wire_store, .inlet = blobs_inlet, .failure = "cannot start: the blob driver did not initialise"},
    {.driver_id = ROOT_DRIVER_HTTPS, .slot = ROOT_SLOT_HTTPS, .takes_settle = true, .start = init_calls, .port = https_port,
     .wire = root_wire_call, .inlet = https_inlet, .failure = "cannot start: the HTTPS driver did not initialise"},
    {.driver_id = ROOT_DRIVER_SOCKET, .slot = HOOK_SOCKET_SLOT, .start = init_sockets, .port = socket_port,
     .wire = root_wire_socket, .inlet = socket_inlet, .failure = "cannot start: the socket driver did not initialise"},
    {.driver_id = ROOT_DRIVER_MEDIA, .slot = ROOT_SLOT_MEDIA, .start = root_media_init, .port = media_port,
     .wire = root_wire_media, .failure = "cannot start: the media driver did not initialise"},
    {.driver_id = ROOT_DRIVER_EXPORTS, .slot = ROOT_SLOT_EXPORTS, .start = root_exports_init, .port = exports_port,
     .wire = root_wire_exports, .inlet = exports_inlet, .failure = "cannot start: the export driver did not initialise"},
    {.driver_id = ROOT_DRIVER_HOOKS, .slot = HOOK_DRIVER_SLOT, .start = root_hooks_init, .port = hooks_port,
     .wire = root_wire_hooks, .failure = "cannot start: the hooks driver did not initialise"},
    {.driver_id = ROOT_DRIVER_CLOCK, .slot = ROOT_SLOT_CLOCK, .start = init_clock, .port = clock_port,
     .wire = root_wire_clock, .inlet = clock_inlet, .failure = "cannot start: the clock driver did not initialise"},
    {.driver_id = ROOT_DRIVER_CONSOLE, .slot = ROOT_SLOT_CONSOLE, .port = console_port, .wire = root_wire_console},
    {.driver_id = ROOT_DRIVER_DROP, .slot = ROOT_SLOT_DROP, .port = drop_port, .wire = root_wire_drop},
};

const root_driver_spec *root_default_drivers(uint8_t *count) {
    *count = ROOT_SLOTS;
    return DEFAULT_DRIVERS;
}

static const root_driver_spec *seated_drivers(const root_memory *memory, uint8_t *count) {
    if (memory->pageline.table_count > 0) {
        *count = memory->pageline.table_count;
        return memory->pageline.table;
    }
    if (memory->pages.table_count > 0) {
        *count = memory->pages.table_count;
        return memory->pages.table;
    }
    if (memory->vault.table_count > 0) {
        *count = memory->vault.table_count;
        return memory->vault.table;
    }
    if (memory->keys.table_count > 0) {
        *count = memory->keys.table_count;
        return memory->keys.table;
    }
    return NULL;
}

const root_driver_spec *root_active_drivers(const root_memory *memory, uint8_t *count) {
    const root_driver_spec *seated = seated_drivers(memory, count);
    if (seated != NULL) return seated;
    if (memory->driver_count > 0 && memory->drivers != NULL) {
        *count = memory->driver_count;
        return memory->drivers;
    }
    if (memory->hooks.planned || memory->args.hooks_port != 0) {
        *count = HOOK_DRIVER_SLOTS;
        return HOOK_DRIVERS;
    }
    return root_default_drivers(count);
}

static bool driver_seen(const root_driver_spec *drivers, uint8_t count, uint8_t driver_id, uint8_t slot) {
    for (uint8_t index = 0; index < count; index++) {
        if (drivers[index].driver_id == driver_id || drivers[index].slot == slot) return true;
    }
    return false;
}

static uint8_t builtin_id_of_wire(root_driver_wire_fn wire) {
    if (wire == root_wire_hooks) return ROOT_DRIVER_HOOKS;
    for (uint8_t index = 0; index < ROOT_SLOTS; index++) {
        if (DEFAULT_DRIVERS[index].wire == wire) return DEFAULT_DRIVERS[index].driver_id;
    }
    return 0;
}

static bool driver_place_sound(const root_driver_spec *spec, uint8_t count) {
    if (spec->driver_id == ROOT_DRIVER_CLOCK && spec->slot != ROOT_SLOT_CLOCK) return false;
    if (spec->driver_id == ROOT_DRIVER_SOCKET && spec->slot + 1u != count) return false;
    return true;
}

static bool driver_row_sound(const root_driver_spec *spec, uint8_t count) {
    uint8_t expected;
    if (spec->driver_id == 0 || spec->slot >= count || spec->port == NULL || spec->wire == NULL) return false;
    expected = builtin_id_of_wire(spec->wire);
    if (expected != 0 && spec->driver_id != expected) return false;
    return driver_place_sound(spec, count);
}

static bool ends_placed(const root_driver_spec *drivers, uint8_t count) {
    bool clock_first = false;
    bool socket_last = false;
    for (uint8_t index = 0; index < count; index++) {
        const root_driver_spec *spec = &drivers[index];
        if (spec->driver_id == ROOT_DRIVER_CLOCK && spec->slot == ROOT_SLOT_CLOCK) clock_first = true;
        if (spec->driver_id == ROOT_DRIVER_SOCKET && spec->slot + 1u == count) socket_last = true;
    }
    return clock_first && socket_last;
}

bool root_drivers_sound(const root_driver_spec *drivers, uint8_t count) {
    if (count == 0) return true;
    if (drivers == NULL || count > DRVLOOP_DRIVERS) return false;
    for (uint8_t index = 0; index < count; index++) {
        const root_driver_spec *spec = &drivers[index];
        if (!driver_row_sound(spec, count)) return false;
        if (driver_seen(drivers, index, spec->driver_id, spec->slot)) return false;
    }
    return ends_placed(drivers, count);
}

int32_t root_drivers_init(const root_crew *crew) {
    uint8_t count = 0;
    const root_driver_spec *drivers = root_active_drivers(crew->memory, &count);
    for (uint8_t index = 0; index < count; index++) {
        const root_driver_spec *spec = &drivers[index];
        if (spec->start != NULL && !spec->start(crew)) {
            const int32_t code = root_fail(crew, spec->failure != NULL ? spec->failure : "cannot start: a driver did not initialise");
            return crew->memory->disk_failed ? ROOT_EXIT_HOST : code;
        }
    }
    if (!root_loop_init(crew)) return root_fail(crew, "cannot start: the driver loop did not initialise");
    if (crew->memory->times.running) drvloop_time(&crew->memory->loop, &crew->memory->times.times);
    return ROOT_GOING;
}
