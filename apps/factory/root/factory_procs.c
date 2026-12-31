#include "apps/factory/root/factory_procs.h"

#include <string.h>

#include "apps/factory/app/factory_app.h"
#include "apps/factory/app/factory_programs.h"
#include "apps/factory/keyfiles/factory_login.h"
#include "apps/factory/root/factory_agent.h"
#include "apps/factory/root/factory_dirs.h"
#include "apps/factory/root/factory_others.h"
#include "apps/factory/root/factory_projects.h"
#include "systems/factory_work/run/catalog/run_catalog.h"

enum { FACTORY_KEY_ALPHABET = 62, FACTORY_LOGIN_WORDS = 128 };

typedef enum {
    FACTORY_PLACE_RUNS = 0,
    FACTORY_PLACE_CACHES,
    FACTORY_PLACE_BRIEFS,
    FACTORY_PLACE_MIRROR,
    FACTORY_PLACE_GATE,
    FACTORY_PLACE_HOOKS,
    FACTORY_PLACE_GH,
    FACTORY_PLACE_BLOBS,
    FACTORY_PLACES
} factory_place;

typedef struct factory_procs_room {
    procd driver;
    factory_programs programs;
    factory_procs_ports ports;
    factory_dirs dirs;
    factory_agent agent;
    bool ported;
    char key[FACTORY_KEY_BYTES + 1];
    char gh_setting[CLONE_ROWS_PATH_MAX + 1];
    char label[LIST_ROWS_LABEL_MAX + 1];
    char disk_roots[DISK_ROWS_ROOTS_MAX + 1];
    disk_rows disk_check;
    uint8_t disk_watch;
    factory_projects projects;
    factory_others others;
    char work_root[ROOT_PATH_BYTES];
    char login[ROOT_PATH_BYTES];
    char login_said[ROOT_PATH_BYTES + FACTORY_LOGIN_WORDS];
    char places[FACTORY_PLACES][ROOT_PATH_BYTES];
} factory_procs_room;

static const char FACTORY_PROCS_FAILURE[] = "factory: the process driver did not start";
static const char FACTORY_WORK_DIR[] = "/work";
static const char *const factory_place_dirs[FACTORY_PLACES] = {
    "/work/runs", "/work/cache", "/work/briefs", "/work/mirror", "/work/gate-mirror", "/work/hooks", "/work/gh", "/blobs"};
static const char FACTORY_HOOKS_HANDLE[] = "hooks";
static const char FACTORY_GH_SETTING[] = "FACTORY_GH_CONFIG_DIR";
static const char FACTORY_GH_REFUSED[] = "factory: FACTORY_GH_CONFIG_DIR must be a plain absolute path of at most 256 bytes\n";
static const char FACTORY_GH_LOGIN[] = "/hosts.yml";
static const char FACTORY_LABEL_SETTING[] = "FACTORY_ISSUE_LABEL";
static const char FACTORY_LABEL_REFUSED[] =
    "factory: FACTORY_ISSUE_LABEL must be 1 to 48 letters, digits, _ and -, and must not begin with -\n";
static const char FACTORY_DISK_SETTING[] = "FACTORY_DISK_ROOTS";
static const char FACTORY_GIT[] = "/usr/bin/git";
static const char FACTORY_USAGE[] = "/usr/bin/du";
static const char FACTORY_GH[] = "/usr/bin/gh";
static const char FACTORY_REMOVE[] = "/usr/bin/rm";
static const char FACTORY_INSTALL[] = "/usr/bin/install";
static const char FACTORY_KEY_FILE[] = "proc.key";
static const char FACTORY_KEY_LETTERS[] = "ABCDEFGHIJKLMNOPQRSTUVWXYZabcdefghijklmnopqrstuvwxyz0123456789";

_Static_assert(sizeof FACTORY_KEY_LETTERS - 1u == FACTORY_KEY_ALPHABET, "the key alphabet has 62 letters");

static factory_procs_room factory_procs;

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
    return data.ops->replace(data.ctx, name, (ports_bytes_t){key, FACTORY_KEY_BYTES}, FACTORY_KEY_MODE) == PORTS_KFS_OK;
}

bool factory_procs_key(char *key, ports_kfs_t data, ports_random_t source) {
    size_t got = 0;
    ports_kfs_err_t said;
    if (key == NULL || data.ops == NULL) return false;
    said = data.ops->read_all(data.ctx, core_str_from_cstr(FACTORY_KEY_FILE), (ports_room_t){key, FACTORY_KEY_BYTES + 1u}, &got);
    if (said == PORTS_KFS_E_NOT_FOUND) return factory_key_make(key, data, source);
    if (said != PORTS_KFS_OK || !factory_key_sound(key, got)) return false;
    key[FACTORY_KEY_BYTES] = 0;
    return true;
}

void factory_procs_use(const factory_procs_ports *ports) {
    factory_procs.ported = ports != NULL;
    if (ports != NULL) factory_procs.ports = *ports;
}

static const procd_dirs_ops factory_procs_dirs_table = {
    .open_dir = factory_dirs_open,
    .close_dir = factory_dirs_close,
};

static const procd_scan_ops factory_procs_scan_table = {pproc_scan_libc};

static void factory_procs_ports_of(void) {
    factory_procs.dirs = (factory_dirs){.sys = &posix_fs_sys_libc, .root = factory_procs.work_root,
                                        .key = factory_procs.agent.key, .toolchains = factory_procs.agent.toolchains,
                                        .login = factory_procs.agent.agy,
                                        .other_tools = factory_projects_tools(&factory_procs.projects), .scan = factory_procs.agent.scan,
                                        .model = {.sys = &factory_model_sys_libc}};
    if (factory_procs.ported) return;
    factory_procs.ports = (factory_procs_ports){
        .sys = &pproc_sys_libc, .sys_ctx = NULL, .scan = &factory_procs_scan_table,
        .dirs_ops = &factory_procs_dirs_table, .dirs_ctx = &factory_procs.dirs,
        .program_sys = &factory_program_sys_libc, .program_ctx = NULL};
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
        .sys_ctx = factory_procs.ports.sys_ctx,
        .dirs = {.ops = factory_procs.ports.dirs_ops, .ctx = factory_procs.ports.dirs_ctx},
        .programs = factory_procs.programs.rows,
        .work_root = factory_procs.work_root, .kinds = factory_procs_kinds(), .program_count = factory_procs.programs.row_count,
        .kill_grace_ms = PROCD_KILL_GRACE_MS, .drain_grace_ms = PROCD_DRAIN_GRACE_MS, .poll_ms = PROCD_POLL_MS,
        .watches = false, .store = &crew->memory->stores, .run_limit = FACTORY_RUN_LIMIT, .flush_ms = PROCD_FLUSH_MS,
        .instance = factory_procs.key, .scan = factory_procs.ports.scan};
    return config;
}

static bool factory_procs_refuse(const root_crew *crew, const char *refusal) {
    root_say_lines(crew, core_str_from_cstr(refusal));
    return false;
}

static core_str_t factory_procs_setting(const root_crew *crew, const char *name) {
    return secrets_local(&crew->memory->store, core_str_from_cstr(name));
}

static bool factory_procs_places(const char *dir) {
    if (!root_path_with(factory_procs.work_root, dir, FACTORY_WORK_DIR)) return false;
    for (uint32_t place = 0; place < FACTORY_PLACES; place++) {
        if (!root_path_with(factory_procs.places[place], dir, factory_place_dirs[place])) return false;
    }
    return true;
}

static bool factory_procs_gh(const root_crew *crew) {
    core_str_t value = factory_procs_setting(crew, FACTORY_GH_SETTING);
    factory_procs.gh_setting[0] = 0;
    if (value.len == 0u) return true;
    if (value.len > CLONE_ROWS_PATH_MAX) return factory_procs_refuse(crew, FACTORY_GH_REFUSED);
    memcpy(factory_procs.gh_setting, value.ptr, value.len);
    factory_procs.gh_setting[value.len] = 0;
    return clone_rows_path_ok(factory_procs.gh_setting) || factory_procs_refuse(crew, FACTORY_GH_REFUSED);
}

static const char *factory_procs_first_label(void) {
    return factory_procs.projects.filed ? factory_projects_first(&factory_procs.projects)->label : list_rows_label;
}

static bool factory_procs_label(const root_crew *crew) {
    core_str_t value = factory_procs_setting(crew, FACTORY_LABEL_SETTING);
    if (value.len == 0u) value = core_str_from_cstr(factory_procs_first_label());
    if (value.len > LIST_ROWS_LABEL_MAX) return factory_procs_refuse(crew, FACTORY_LABEL_REFUSED);
    memcpy(factory_procs.label, value.ptr, value.len);
    factory_procs.label[value.len] = 0;
    return list_rows_label_ok(factory_procs.label) || factory_procs_refuse(crew, FACTORY_LABEL_REFUSED);
}

static uint8_t factory_procs_disk_mode(void) {
    const factory_procs_ports *ports = &factory_procs.ports;
    if (factory_procs.disk_check.row.template_count <= DISK_ROWS_FIXED_HEAD) return RUN_DISK_WATCH_WORK_LONG;
    bool there = factory_program_runnable(ports->program_sys, ports->program_ctx, factory_procs.disk_check.row.path);
    return there ? RUN_DISK_WATCH_ON : RUN_DISK_WATCH_NO_PROGRAM;
}

uint8_t factory_procs_disk_watch(void) {
    return factory_procs.disk_watch;
}

static bool factory_procs_disk(const root_crew *crew) {
    core_str_t value = factory_procs_setting(crew, FACTORY_DISK_SETTING);
    disk_rows_spec spec;
    factory_procs.disk_watch = 0u;
    if (value.len > DISK_ROWS_ROOTS_MAX) {
        return factory_procs_refuse(crew, disk_rows_refusal_text(DISK_ROWS_ERR_ROOTS_LEN));
    }
    if (value.len > 0u && memchr(value.ptr, 0, value.len) != NULL) {
        return factory_procs_refuse(crew, disk_rows_refusal_text(DISK_ROWS_ERR_ROOTS_WORD));
    }
    if (value.len > 0u) memcpy(factory_procs.disk_roots, value.ptr, value.len);
    factory_procs.disk_roots[value.len] = 0;
    spec = factory_agent_disk(&factory_procs.agent, factory_procs.work_root, factory_procs.disk_roots);
    if (disk_rows_build(&spec, &factory_procs.disk_check)) {
        factory_procs.disk_watch = factory_procs_disk_mode();
        return true;
    }
    return factory_procs_refuse(crew, disk_rows_refusal_text(factory_procs.disk_check.err));
}

static bool factory_procs_projects(const root_crew *crew) {
    const factory_projects_given given = {.image = factory_procs_setting(crew, factory_agent_image_setting),
                                          .toolchains = factory_procs_setting(crew, factory_agent_toolchains_setting),
                                          .label = factory_procs_setting(crew, FACTORY_LABEL_SETTING)};
    const char *refusal = factory_projects_refusal(&factory_procs.projects, crew->memory->data, &given);
    return refusal == NULL || factory_procs_refuse(crew, refusal);
}

static core_str_t factory_procs_tools(const root_crew *crew) {
    if (!factory_procs.projects.filed || factory_procs_setting(crew, factory_agent_image_setting).len == 0u) {
        return factory_procs_setting(crew, factory_agent_toolchains_setting);
    }
    return core_str_from_cstr(factory_projects_first(&factory_procs.projects)->tools);
}

static bool factory_procs_agent(const root_crew *crew) {
    factory_agent_settings given = {.image = factory_procs_setting(crew, factory_agent_image_setting),
                                    .key = factory_procs_setting(crew, factory_agent_key_setting),
                                    .toolchains = factory_procs_tools(crew),
                                    .scan = factory_procs_setting(crew, factory_agent_scan_setting),
                                    .engine = factory_procs_setting(crew, factory_agent_engine_setting),
                                    .login = factory_procs_setting(crew, factory_agent_login_setting),
                                    .out = factory_procs_setting(crew, factory_agent_out_setting),
                                    .opencode_out = factory_procs_setting(crew, factory_agent_opencode_out_setting),
                                    .model = factory_procs_setting(crew, factory_agent_model_setting)};
    factory_agent_places places = {.runs = factory_procs.places[FACTORY_PLACE_RUNS],
                                   .caches = factory_procs.places[FACTORY_PLACE_CACHES],
                                   .briefs = factory_procs.places[FACTORY_PLACE_BRIEFS]};
    const char *refusal = factory_agent_refusal(&factory_procs.agent, &given, &places);
    if (refusal != NULL) return factory_procs_refuse(crew, refusal);
    factory_procs_ports_of();
    refusal = factory_dirs_refusal(&factory_procs.dirs);
    return refusal == NULL || factory_procs_refuse(crew, refusal);
}

static const char *factory_procs_hub_config(void) {
    return factory_procs.gh_setting[0] == 0 ? factory_procs.places[FACTORY_PLACE_GH] : factory_procs.gh_setting;
}

static bool factory_procs_login(const root_crew *crew) {
    core_buf_t said;
    if (!root_path_with(factory_procs.login, factory_procs_hub_config(), FACTORY_GH_LOGIN)) return false;
    CORE_BUF_START(&said, factory_procs.login_said);
    if (!factory_login_refused(&factory_procs.dirs.model, factory_procs.login, &said)) return true;
    return factory_procs_refuse(crew, core_buf_cstr(&said));
}

static void factory_procs_code_rows(factory_programs_spec *spec) {
    char(*places)[ROOT_PATH_BYTES] = factory_procs.places;
    spec->container = factory_agent_spec(&factory_procs.agent);
    for (uint32_t index = 0; index < CONTAINER_BESIDE; index++) spec->beside[index] = factory_agent_beside(&factory_procs.agent, index);
    spec->clone = (clone_rows_spec){.git = FACTORY_GIT, .usage = FACTORY_USAGE, .mirror = places[FACTORY_PLACE_MIRROR],
                                    .hooks = places[FACTORY_PLACE_HOOKS], .gate = places[FACTORY_PLACE_GATE],
                                    .blobs = places[FACTORY_PLACE_BLOBS]};
    spec->scan = factory_agent_scan(&factory_procs.agent, places[FACTORY_PLACE_BLOBS]);
    spec->said = factory_agent_said(&factory_procs.agent, places[FACTORY_PLACE_BLOBS]);
    spec->disk = factory_agent_disk(&factory_procs.agent, factory_procs.work_root, factory_procs.disk_roots);
    spec->discard = (discard_rows_spec){.remove = FACTORY_REMOVE, .work = factory_procs.work_root};
}

static void factory_procs_hub_rows(factory_programs_spec *spec) {
    char(*places)[ROOT_PATH_BYTES] = factory_procs.places;
    const char *home = places[FACTORY_PLACE_GH];
    const char *blobs = places[FACTORY_PLACE_BLOBS];
    const char *config = factory_procs_hub_config();
    const char *repository = factory_projects_first(&factory_procs.projects)->repository;
    const char *people = factory_projects_first(&factory_procs.projects)->people;
    spec->brief = (brief_rows_spec){.github = FACTORY_GH, .git = FACTORY_GIT, .install = FACTORY_INSTALL, .home = home,
                                    .config = config, .blobs = blobs, .repository = repository, .people = people};
    spec->issues = (list_rows_spec){.github = FACTORY_GH, .home = home, .config = config, .label = factory_procs.label,
                                    .repository = repository};
    spec->pull = (pull_rows_spec){.program = FACTORY_GH, .home = home, .config = config, .repository = repository};
    spec->publish = (publish_rows_spec){.git = FACTORY_GIT, .hub = FACTORY_GH, .blobs = blobs, .home = home, .config = config,
                                          .repository = repository};
}

static bool factory_procs_others(const root_crew *crew, factory_programs_spec *spec) {
    const projects_row *first = factory_projects_first(&factory_procs.projects);
    factory_others *others = &factory_procs.others;
    const char *refusal;
    if (!factory_others_specs(others, &factory_procs.projects.list, &factory_procs.agent, spec)) return false;
    refusal = factory_others_refusal(others, &factory_procs.dirs);
    if (refusal != NULL) return factory_procs_refuse(crew, refusal);
    spec->more = others->specs;
    spec->more_count = others->count;
    if (factory_procs.projects.filed && first->gate_repository[0] == 0) spec->clone.gate = NULL;
    return true;
}

static bool factory_procs_rows(const root_crew *crew) {
    static factory_programs_spec spec;
    memset(&spec, 0, sizeof spec);
    factory_procs_code_rows(&spec);
    factory_procs_hub_rows(&spec);
    return factory_procs_others(crew, &spec) && factory_programs_build(&factory_procs.programs, &spec);
}

static bool factory_procs_hooks(void) {
    void *ctx = factory_procs.ports.dirs_ctx;
    int64_t descriptor = factory_procs.ports.dirs_ops->open_dir(ctx, FACTORY_HOOKS_HANDLE, sizeof FACTORY_HOOKS_HANDLE - 1u);
    if (descriptor < 0) return false;
    factory_procs.ports.dirs_ops->close_dir(ctx, descriptor);
    return true;
}

static bool factory_procs_settings(const root_crew *crew) {
    if (!factory_procs_gh(crew) || !factory_procs_projects(crew) || !factory_procs_agent(crew)) return false;
    return factory_procs_login(crew) && factory_procs_label(crew) && factory_procs_disk(crew);
}

static bool factory_procs_start(const root_crew *crew) {
    procd_config config;
    if (!factory_procs_places(crew->memory->args.dir)) return false;
    if (!factory_procs_key(factory_procs.key, crew->memory->data, crew->world->random)) return false;
    if (!factory_procs_settings(crew)) return false;
    if (!factory_procs_rows(crew) || !factory_procs_hooks()) return false;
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

factory_procs_made factory_procs_view(void) {
    return (factory_procs_made){.programs = &factory_procs.programs, .projects = &factory_procs.projects.list,
                                .dirs = &factory_procs.dirs};
}
