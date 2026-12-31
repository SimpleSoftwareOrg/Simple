#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#include "lib/drv/rootserve/rootserve.h"
#include "lib/drv/roottimes/roottimes.h"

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
    [ROOT_DRIVER_STORE] = "store",
    [ROOT_DRIVER_LINE] = "line",
};

static uint8_t driver_id_at(const root_memory *memory, uint8_t slot) {
    uint8_t count = 0;
    const root_driver_spec *drivers = root_active_drivers(memory, &count);
    for (uint8_t index = 0; index < count; index++) {
        if (drivers[index].slot == slot) return drivers[index].driver_id;
    }
    return 0;
}

static const char *driver_name(uint8_t driver_id) {
    if (driver_id >= sizeof DRIVER_NAMES / sizeof DRIVER_NAMES[0]) return NULL;
    return DRIVER_NAMES[driver_id];
}

static void put_slow_driver(core_buf_t *line, uint8_t driver_id) {
    if (driver_name(driver_id) != NULL) {
        root_line_put(line, driver_name(driver_id));
        return;
    }
    root_line_put(line, "driver-");
    core_buf_put_u64(line, driver_id);
}

static void put_split(core_buf_t *line, const root_spent *spent) {
    static const char *const NAMES[ROOT_SPENT_PARTS] = {" (look-up ", ", connect ", ", handshake ", ", answer "};
    uint32_t any = 0;
    for (uint8_t part = 0; part < ROOT_SPENT_PARTS; part++) any |= spent->millis[part];
    if (any == 0) return;
    for (uint8_t part = 0; part < ROOT_SPENT_PARTS; part++) {
        root_line_put(line, NAMES[part]);
        core_buf_put_u64(line, spent->millis[part]);
    }
    root_line_put(line, ")");
}

static void say_slow_turn(void *context, uint8_t slot, uint32_t millis) {
    const root_crew *crew = context;
    uint8_t driver_id = driver_id_at(crew->memory, slot);
    core_buf_t line;
    root_line_open(crew, &line);
    root_line_put(&line, "slow turn: ");
    put_slow_driver(&line, driver_id);
    root_line_put(&line, " ");
    core_buf_put_u64(&line, millis);
    root_line_put(&line, " ms");
    if (driver_id == ROOT_DRIVER_HTTPS) put_split(&line, &crew->memory->counter.spent);
    root_line_say(crew, &line, false);
}

core_str_t root_part_name(const root_memory *memory, uint8_t part) {
    const char *name = driver_name(driver_id_at(memory, part));
    if (part == ROOT_TIMES_RUN) return core_str_from_cstr("run");
    return core_str_from_cstr(name == NULL ? "driver" : name);
}

static bool loop_begun(root_memory *memory, const drvloop_config *config) {
    const drvloop_slow_port slow = {.context = &memory->crew, .say = say_slow_turn};
    if (!drvloop_init(&memory->loop, config)) return false;
    drvloop_shut(&memory->loop, memory->shut);
    drvloop_indoors(&memory->loop, memory->shut);
    return drvloop_tell_slow(&memory->loop, &slow);
}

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
        if (spec->driver_id == ROOT_DRIVER_HTTPS) config.outside = (spec->slot + 1u) & UINT8_MAX;
    }
    memory->crew = *crew;
    return loop_begun(memory, &config);
}
