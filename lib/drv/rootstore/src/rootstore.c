#include "lib/base/core/narrow.h"
#include "lib/drv/rootstore/rootstore.h"

#include <stdbool.h>
#include <stddef.h>
#include <string.h>

static const char SOCKET_LINE[] = "KEYSTORE_SOCKET";
static const char ROLE_LINE[] = "KEYSTORE_ROLE";
static const char SECRET_LINE[] = "KEYSTORE_SECRET";
static const char NOT_KNOWN[] = "cannot start: the credentials file names a key store, and this program has no use for one";
static const char NOT_SOUND[] = "cannot start: the key store is not set up: the credentials file needs KEYSTORE_SOCKET, an absolute path of at most "
                                "107 bytes, and KEYSTORE_ROLE and KEYSTORE_SECRET, each 1 to 64 letters, digits or -, and none with _HOSTS";
static const char NO_MEANING[] = "cannot start: the credentials file has a line that begins like those of the key store and is none of them: ";
static const char LINE_BEGIN[] = "KEYSTORE_";
static const char NO_SEAT[] = "cannot start: the key store found no place among the drivers";

static bool given(const root_memory *memory, const char *name) {
    return credfile_value(&memory->store.index, core_str_from_cstr(name)).ptr != NULL;
}

static core_str_t line_of(const root_memory *memory, const char *name) {
    return secrets_local(&memory->store, core_str_from_cstr(name));
}

static bool meant(core_str_t name) {
    return core_str_eq(name, core_str_from_cstr(SOCKET_LINE)) || core_str_eq(name, core_str_from_cstr(ROLE_LINE)) ||
           core_str_eq(name, core_str_from_cstr(SECRET_LINE));
}

static core_str_t line_without_meaning(const credfile *file) {
    const size_t begin = sizeof LINE_BEGIN - 1u;
    for (uint32_t index = 0; index < file->count && index < CREDFILE_KEYS; index++) {
        const credfile_entry *entry = &file->entry[index];
        const core_str_t name = {file->bytes + entry->key_at, entry->key_len};
        if (entry->kind == CREDFILE_HOST_LINE || name.len < begin || memcmp(name.ptr, LINE_BEGIN, begin) != 0) continue;
        if (!meant(name)) return name;
    }
    return (core_str_t){NULL, 0};
}

static bool store_begin(const root_crew *crew, const root_key_store *plan) {
    root_memory *memory = crew->memory;
    keystore_config config = {.host = &memory->host, .sys = crew->world->local, .sys_context = crew->world->local_context,
                              .mono = crew->world->mono, .wall = crew->world->wall,
                              .socket = line_of(memory, SOCKET_LINE), .folder = core_str_from_cstr(plan->folder),
                              .role = line_of(memory, ROLE_LINE), .secret = line_of(memory, SECRET_LINE),
                              .events = plan->events};
    config.rules = plan->rules(&config.rule_count);
    secrets_keys_apart(&memory->store, config.rules, config.rule_count);
    return keystore_init(&memory->vault.store, &config);
}

int32_t root_store_take(const root_crew *crew, const root_key_store *plan) {
    root_memory *memory = crew->memory;
    const core_str_t stray = line_without_meaning(&memory->store.index);
    if (stray.ptr != NULL) return root_fail_on(crew, NO_MEANING, stray);
    if (!given(memory, SOCKET_LINE) && !given(memory, ROLE_LINE) && !given(memory, SECRET_LINE)) return ROOT_GOING;
    if (plan == NULL) return root_fail(crew, NOT_KNOWN);
    if (!store_begin(crew, plan)) return root_fail(crew, NOT_SOUND);
    memory->vault.used = true;
    return ROOT_GOING;
}

keystore *root_store_of(root_memory *memory) { return memory->vault.used ? &memory->vault.store : NULL; }

static drv store_port(const root_crew *crew) { return keystore_driver(&crew->memory->vault.store); }

static bool wire_nothing(root_wiring *wiring, const ev_system *system, const root_wish *wish) {
    (void)wiring;
    (void)system;
    (void)wish;
    return false;
}

static const drv_inlet *store_inlet(const root_memory *memory) { return &memory->vault.store.inlet; }

int32_t root_store_seat(const root_crew *crew, const root_driver_spec *drivers, uint8_t count) {
    root_vault *vault = &crew->memory->vault;
    uint8_t socket_slot;
    if (!vault->used) return ROOT_GOING;
    if (drivers == NULL || count == 0 || count >= DRVLOOP_DRIVERS) return root_fail(crew, NO_SEAT);
    socket_slot = core_at_most_u8(count - 1u, DRVLOOP_DRIVERS);
    for (uint8_t index = 0; index < count; index++) {
        vault->table[index] = drivers[index];
        if (drivers[index].slot == socket_slot) vault->table[index].slot = count;
    }
    vault->table[count] = (root_driver_spec){.driver_id = ROOT_DRIVER_STORE, .slot = socket_slot, .port = store_port,
                                             .wire = wire_nothing, .inlet = store_inlet};
    vault->table_count = core_at_most_u8(count + 1u, DRVLOOP_DRIVERS);
    return ROOT_GOING;
}

void root_store_end(const root_crew *crew) {
    root_vault *vault = &crew->memory->vault;
    if (vault->used) keystore_wipe(&vault->store);
    vault->used = false;
}
