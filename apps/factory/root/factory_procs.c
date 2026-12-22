#include "apps/factory/root/factory_procs.h"

#include <limits.h>
#include <string.h>

#include "apps/factory/app/factory_app.h"
#include "apps/factory/app/factory_programs.h"
#include "systems/factory_work/run/catalog/run_catalog.h"

enum {
    FACTORY_KEY_ALPHABET = 62,
    FACTORY_MEMORY_MIB = 4096,
    FACTORY_MIB = 1048576,
    FACTORY_CPU_MILLIS = 1500,
    FACTORY_PIDS = 256,
    FACTORY_COMMAND_WORDS = 2
};

typedef struct factory_procs_room {
    procd driver;
    factory_programs programs;
    factory_procs_ports ports;
    factory_dirs dirs;
    bool ported;
    char key[FACTORY_KEY_BYTES + 1];
    char work_root[ROOT_PATH_BYTES];
} factory_procs_room;

static const char FACTORY_PROCS_FAILURE[] = "factory: the process driver did not start";
static const char FACTORY_WORK_DIR[] = "/work";
static const char FACTORY_KEY_FILE[] = "proc.key";
static const char FACTORY_KEY_LETTERS[] = "ABCDEFGHIJKLMNOPQRSTUVWXYZabcdefghijklmnopqrstuvwxyz0123456789";
static const char FACTORY_DOCKER[] = "/usr/bin/docker";
static const char FACTORY_PREFIX[] = "factory";
static const char FACTORY_IMAGE[] = "busybox@sha256:d08c8fa1bd2ff48a2e28bab531d5076edf66eed42730a526557206210ebe529c";
static const char *const factory_command[FACTORY_COMMAND_WORDS] = {"seq", "1000"};

_Static_assert(sizeof FACTORY_KEY_LETTERS - 1u == FACTORY_KEY_ALPHABET, "the key alphabet has 62 letters");

static factory_procs_room factory_procs;

static bool factory_dirs_path(factory_dirs *dirs, const char *handle, size_t len) {
    size_t root_len;
    char *path;
    if (dirs == NULL || dirs->sys == NULL || dirs->root == NULL || handle == NULL || len == 0u) return false;
    if (handle[0] == '/') return false;
    root_len = strlen(dirs->root);
    if (root_len + len + 2u > FACTORY_DIRS_PATH) return false;
    path = dirs->path;
    memcpy(path, dirs->root, root_len);
    path[root_len] = '/';
    memcpy(path + root_len + 1u, handle, len);
    path[root_len + 1u + len] = 0;
    return true;
}

static void factory_dirs_make(factory_dirs *dirs, size_t from) {
    char *path = dirs->path;
    for (size_t index = from; path[index] != 0; index++) {
        if (path[index] != '/') continue;
        path[index] = 0;
        (void)dirs->sys->mkdir(dirs->sys_ctx, path, FACTORY_DIRS_MODE);
        path[index] = '/';
    }
    (void)dirs->sys->mkdir(dirs->sys_ctx, path, FACTORY_DIRS_MODE);
}

int64_t factory_dirs_open(void *ctx, const char *handle, size_t len) {
    factory_dirs *dirs = ctx;
    if (!factory_dirs_path(dirs, handle, len)) return FACTORY_DIRS_FAILED;
    (void)dirs->sys->mkdir(dirs->sys_ctx, dirs->root, FACTORY_DIRS_MODE);
    factory_dirs_make(dirs, strlen(dirs->root) + 1u);
    return dirs->sys->open_dir(dirs->sys_ctx, dirs->path);
}

void factory_dirs_close(void *ctx, int64_t descriptor) {
    const factory_dirs *dirs = ctx;
    if (dirs == NULL || dirs->sys == NULL || descriptor < 0 || descriptor > INT_MAX) return;
    (void)dirs->sys->close(dirs->sys_ctx, descriptor & INT_MAX);
}

static bool factory_key_sound(const char *key, size_t len) {
    if (len != FACTORY_KEY_BYTES) return false;
    for (size_t index = 0; index < len; index++) {
        if (key[index] == 0 || strchr(FACTORY_KEY_LETTERS, key[index]) == NULL) return false;
    }
    return true;
}

static bool factory_key_make(char *key, ports_kfs_t data, ports_random_t source) {
    uint8_t bytes[FACTORY_KEY_BYTES];
    core_str_t name = core_str_from_cstr(FACTORY_KEY_FILE);
    if (source.ops == NULL || source.ops->fill(source.ctx, bytes, sizeof bytes) != PORTS_RANDOM_OK) return false;
    for (size_t index = 0; index < sizeof bytes; index++) key[index] = FACTORY_KEY_LETTERS[bytes[index] % FACTORY_KEY_ALPHABET];
    key[FACTORY_KEY_BYTES] = 0;
    return data.ops->replace(data.ctx, name, key, FACTORY_KEY_BYTES, FACTORY_KEY_MODE) == PORTS_KFS_OK;
}

bool factory_procs_key(char *key, ports_kfs_t data, ports_random_t source) {
    size_t got = 0;
    ports_kfs_err_t said;
    if (key == NULL || data.ops == NULL) return false;
    said = data.ops->read_all(data.ctx, core_str_from_cstr(FACTORY_KEY_FILE), key, FACTORY_KEY_BYTES + 1u, &got);
    if (said == PORTS_KFS_E_NOT_FOUND) return factory_key_make(key, data, source);
    if (said != PORTS_KFS_OK || !factory_key_sound(key, got)) return false;
    key[FACTORY_KEY_BYTES] = 0;
    return true;
}

void factory_procs_use(const factory_procs_ports *ports) {
    factory_procs.ported = ports != NULL;
    if (ports != NULL) factory_procs.ports = *ports;
}

static void factory_procs_ports_of(void) {
    if (factory_procs.ported) return;
    factory_procs.dirs = (factory_dirs){.sys = &posix_fs_sys_libc, .sys_ctx = NULL, .root = factory_procs.work_root};
    factory_procs.ports = (factory_procs_ports){
        .sys = &pproc_sys_libc, .sys_ctx = NULL, .scan = pproc_scan_libc,
        .dirs = {.open_dir = factory_dirs_open, .close_dir = factory_dirs_close, .ctx = &factory_procs.dirs}};
}

static container_spec factory_procs_spec(void) {
    container_spec spec = {.docker = FACTORY_DOCKER, .prefix = FACTORY_PREFIX, .image = FACTORY_IMAGE,
                           .command = factory_command, .command_count = FACTORY_COMMAND_WORDS,
                           .memory_bytes = (uint64_t)FACTORY_MEMORY_MIB * FACTORY_MIB,
                           .cpu_millis = FACTORY_CPU_MILLIS, .pids = FACTORY_PIDS};
    return spec;
}

static procd_kinds factory_procs_kinds(void) {
    procd_kinds kinds = {.system = FACTORY_TASK, .start_wanted = RUN_PROC_START_WANTED, .kill_wanted = RUN_PROC_KILL_WANTED,
                         .started = RUN_PROC_STARTED, .exited = RUN_PROC_EXITED, .killed = RUN_PROC_KILLED,
                         .timed_out = RUN_PROC_TIMED_OUT, .unknown = RUN_PROC_UNKNOWN,
                         .start_refused = RUN_PROC_START_REFUSED, .output_stored = RUN_PROC_OUTPUT_STORED,
                         .blob_stored = RUN_IO_BLOB_STORED};
    return kinds;
}

static procd_config factory_procs_config(const root_crew *crew) {
    procd_config config = {
        .host = &crew->memory->host, .mono = crew->world->mono, .sys = factory_procs.ports.sys,
        .sys_ctx = factory_procs.ports.sys_ctx, .dirs = factory_procs.ports.dirs, .programs = factory_procs.programs.rows,
        .work_root = factory_procs.work_root, .kinds = factory_procs_kinds(), .program_count = FACTORY_PROGRAMS,
        .kill_grace_ms = PROCD_KILL_GRACE_MS, .drain_grace_ms = PROCD_DRAIN_GRACE_MS, .poll_ms = PROCD_POLL_MS,
        .watches = false, .store = &crew->memory->stores, .run_limit = FACTORY_RUN_LIMIT, .flush_ms = PROCD_FLUSH_MS,
        .instance = factory_procs.key, .scan = factory_procs.ports.scan};
    return config;
}

static bool factory_procs_start(const root_crew *crew) {
    container_spec spec = factory_procs_spec();
    procd_config config;
    if (!root_path_with(factory_procs.work_root, crew->memory->args.dir, FACTORY_WORK_DIR)) return false;
    factory_procs_ports_of();
    if (!factory_procs_key(factory_procs.key, crew->memory->data, crew->world->random)) return false;
    if (!factory_programs_build(&factory_procs.programs, &spec)) return false;
    config = factory_procs_config(crew);
    return procd_init(&factory_procs.driver, &config);
}

static drv factory_procs_port(const root_crew *crew) {
    (void)crew;
    return procd_driver(&factory_procs.driver);
}

static bool factory_procs_store(root_wiring *wiring, uint16_t system) {
    for (uint16_t index = 0; index < wiring->store_count; index++) {
        const blobs_kinds *known = &wiring->stores[index];
        if (known->system == system && known->stored_kind == RUN_IO_BLOB_STORED) return true;
    }
    if (wiring->store_count >= BLOBS_KINDS) return false;
    wiring->stores[wiring->store_count] = (blobs_kinds){.system = system, .stored_kind = RUN_IO_BLOB_STORED, .stored_only = true};
    wiring->store_count++;
    return true;
}

static bool factory_procs_wire(root_wiring *wiring, const ev_system *system, const root_wish *wish) {
    (void)system;
    if (wiring == NULL || wish == NULL || wiring->binding_count >= DRVLOOP_BINDINGS) return false;
    if (wish->kind != RUN_PROC_START_WANTED && wish->kind != RUN_PROC_KILL_WANTED) return false;
    if (wish->kind == RUN_PROC_START_WANTED && !factory_procs_store(wiring, wish->system)) return false;
    wiring->bindings[wiring->binding_count] = (drv_binding){.system = wish->system, .kind = wish->kind, .driver = wish->slot};
    wiring->binding_count++;
    return true;
}

static const drv_inlet *factory_procs_inlet(const root_memory *memory) {
    (void)memory;
    return &factory_procs.driver.inlet;
}

root_driver_spec factory_procs_row(void) {
    return (root_driver_spec){.driver_id = FACTORY_PROCS_DRIVER, .slot = FACTORY_PROCS_SLOT,
                              .failure = FACTORY_PROCS_FAILURE, .start = factory_procs_start, .port = factory_procs_port,
                              .wire = factory_procs_wire, .inlet = factory_procs_inlet};
}
