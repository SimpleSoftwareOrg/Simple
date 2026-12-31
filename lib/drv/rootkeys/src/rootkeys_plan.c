#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>
#include <string.h>

#include "lib/base/core/narrow.h"
#include "lib/drv/rootkeys/rootkeys.h"
#include "lib/drv/rootkeys/src/rootkeys_internal.h"

static const char NOT_HEARD[] = "the program does not take its events";
static const char ROOT_KEYS_SILENT[] = "; the keys of that page have no value now, also not from the credentials file; repair this and restart";
static const char NOT_SHUT[] = "the table of the key page is not sound; its keys still come from the credentials file";
static const char NO_SEAT[] = "the program has no place for its driver";

void root_keys_say_off(const root_crew *crew, const char *cause) {
    root_warn_on(crew, "no key page: ", core_str_from_cstr(cause));
}

void root_keys_say_shut(const root_crew *crew, const char *cause) {
    core_buf_t line;
    root_line_open(crew, &line);
    root_line_put(&line, "no key page: ");
    root_line_put(&line, cause);
    root_line_put(&line, ROOT_KEYS_SILENT);
    root_line_say(crew, &line, true);
}

void root_keys_shut(const root_crew *crew, const root_key_page *page) {
    size_t count = 0;
    const keybook_rule *rules = page->rules == NULL ? NULL : page->rules(&count);
    if (!secrets_keys_shut(&crew->memory->store, rules, count)) root_warn(crew, NOT_SHUT);
}

static bool root_keys_input(const ev_system *system, uint16_t kind) {
    for (uint16_t index = 0; index < system->input_count; index++) {
        if (system->inputs[index].kind == kind) return true;
    }
    return false;
}

static bool root_keys_heard(const root_key_page *page, const ev_application *application) {
    const keyserve_events *events = &page->events;
    const ev_system *system;
    if (page->rules == NULL || page->asks.ops == NULL || page->asks.ops->page == NULL) return false;
    if (events->ops == NULL || events->ops->page == NULL || events->ops->valid == NULL) return false;
    if (events->system >= application->system_count) return false;
    system = application->systems[events->system];
    return system != NULL && root_keys_input(system, events->changed_kind) && root_keys_input(system, events->page_kind);
}

static core_str_t root_keys_line(const root_memory *memory, const char *name) {
    return secrets_local(&memory->store, core_str_from_cstr(name));
}

static bool root_keys_any(const root_keys_lines *lines) {
    return lines->dir.ptr != NULL || lines->port.ptr != NULL || lines->origin.ptr != NULL || lines->audience.ptr != NULL;
}

static void root_keys_keep_site(root_keys *keys, const root_keys_lines *lines) {
    memcpy(keys->origin_bytes, lines->origin.ptr, lines->origin.len);
    memcpy(keys->audience_bytes, lines->audience.ptr, lines->audience.len);
    keys->origin = (core_str_t){keys->origin_bytes, lines->origin.len};
    keys->audience = (core_str_t){keys->audience_bytes, lines->audience.len};
}

static void root_keys_keep_dir(root_keys *keys, core_str_t dir) {
    while (dir.len > 1 && dir.ptr[dir.len - 1u] == '/') dir.len--;
    memcpy(keys->dir, dir.ptr, dir.len);
}

static void root_keys_say_problem(const root_crew *crew, const root_keys_verdict *verdict) {
    if (verdict->dir_usable) {
        root_keys_say_off(crew, verdict->problem);
        return;
    }
    root_keys_say_shut(crew, verdict->problem);
}

static void root_keys_decide(const root_crew *crew, const root_keys_lines *lines) {
    root_memory *memory = crew->memory;
    root_keys *keys = &memory->keys;
    root_keys_around around = {.data_dir = memory->args.dir,
                               .issuer = memory->access.edge.issuer,
                               .audience = memory->access.edge.audience,
                               .ports = {memory->args.port, memory->args.media_port, memory->args.hooks_port,
                                         memory->args.line_port, root_port_named(memory, "PAGE_PORT")}};
    root_keys_verdict verdict = root_keys_judge(lines, &around);
    keys->book_wanted = verdict.dir_usable;
    if (verdict.dir_usable) root_keys_keep_dir(keys, lines->dir);
    if (verdict.problem != NULL) {
        root_keys_say_problem(crew, &verdict);
        return;
    }
    keys->port = verdict.port;
    root_keys_keep_site(keys, lines);
    keys->planned = true;
}

static void root_keys_apart(const root_crew *crew, const root_key_page *page) {
    size_t count = 0;
    const keybook_rule *rules = page->rules == NULL ? NULL : page->rules(&count);
    secrets_keys_apart(&crew->memory->store, rules, count);
}

void root_keys_take(const root_crew *crew, const root_key_page *page, const ev_application *application) {
    root_memory *memory = crew->memory;
    root_keys_lines lines = {.dir = root_keys_line(memory, "KEYS_DIR"),
                             .port = root_keys_line(memory, "KEYS_PORT"),
                             .origin = root_keys_line(memory, "KEYS_ORIGIN"),
                             .audience = root_keys_line(memory, "KEYS_AUDIENCE")};
    if (page == NULL) return;
    root_keys_apart(crew, page);
    if (root_keys_heard(page, application)) memory->keys.page = page;
    if (!root_keys_any(&lines)) return;
    root_keys_shut(crew, page);
    if (memory->keys.page == NULL) {
        root_keys_say_shut(crew, NOT_HEARD);
        return;
    }
    root_keys_decide(crew, &lines);
}

static drv root_keys_port(const root_crew *crew) {
    root_keys *keys = &crew->memory->keys;
    return keys->listening ? keyserve_driver(&keys->server) : root_idle_driver();
}

static bool root_keys_wire_nothing(root_wiring *wiring, const ev_system *system, const root_wish *wish) {
    (void)wiring;
    (void)system;
    (void)wish;
    return false;
}

static const drv_inlet *root_keys_inlet(const root_memory *memory) {
    return &memory->keys.server.inlet;
}

static bool root_keys_seatable(const root_driver_spec *drivers, uint8_t count) {
    if (drivers == NULL || count == 0 || count >= DRVLOOP_DRIVERS) return false;
    for (uint8_t index = 0; index < count; index++) {
        if (drivers[index].driver_id == ROOT_DRIVER_KEYS) return false;
    }
    return true;
}

static void root_keys_table(root_keys *keys, const root_driver_spec *drivers, uint8_t count) {
    uint8_t socket_slot = 0;
    if (count == 0 || count >= DRVLOOP_DRIVERS || !core_narrow_u8(count - 1u, &socket_slot)) return;
    for (uint8_t index = 0; index < count; index++) {
        keys->table[index] = drivers[index];
        if (drivers[index].slot == socket_slot) keys->table[index].slot = count;
    }
    keys->table[count] = (root_driver_spec){.driver_id = ROOT_DRIVER_KEYS, .slot = socket_slot, .port = root_keys_port,
                                            .wire = root_keys_wire_nothing, .inlet = root_keys_inlet};
    keys->table_count = core_at_most_u8(count + 1u, DRVLOOP_DRIVERS);
}

void root_keys_seat(const root_crew *crew, const root_driver_spec *drivers, uint8_t count) {
    root_keys *keys = &crew->memory->keys;
    if (!keys->planned) return;
    if (root_keys_seatable(drivers, count)) {
        root_keys_table(keys, drivers, count);
        return;
    }
    keys->planned = false;
    root_keys_say_off(crew, NO_SEAT);
}
