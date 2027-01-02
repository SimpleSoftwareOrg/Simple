#include "apps/factory/check/tests/check_plant.h"

#include <errno.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "apps/factory/app/factory_app.h"
#include "lib/io/posix_clock/posix_clock.h"
#include "lib/io/posix_fs/posix_fs.h"
#include "lib/io/posix_rand/posix_rand.h"
#include "lib/mod/ui/catalog/ui_catalog.h"
#include "systems/factory_work/screen/catalog/screen_catalog.h"
#include "systems/factory_work/screen/screen_press/screen_press.h"
#include "systems/factory_work/system/factory_system.h"

extern char *mkdtemp(char *template_name);

enum {
    ROOM = 32,
    SCREEN = 1,
    SYSTEMS = 4,
    FOLDER_MODE = 0700,
    FILE_MODE = 0600,
    CONN = 7,
    OTHER_CONN = 8,
    REFUSALS = 8,
    TEXT_MOST = 64,
    CUT_ROOM = 1048576
};

static const char press_line[] = "{\"version\":\"1.0\",\"action\":{\"name\":\"add\",\"surfaceId\":"
                                 "\"skeleton\","
                                 "\"sourceComponentId\":\"add_button\",\"timestamp\":\"1970-01-01T00:00:01."
                                 "000Z\",\"context\":{}}}";

typedef struct press_payload {
    ui_action action;
    char line[sizeof press_line - 1];
} press_payload;

typedef struct plant_text {
    uint32_t bytes;
    uint8_t reserved[sizeof(uint32_t)];
} plant_text;

typedef struct plant_world {
    evhost host;
    evhost_report report;
    posix_clock_t clock;
    posix_fs_t files;
    rawfile_guard guard;
    bool locked;
} plant_world;

typedef struct plant_app {
    const ev_entry *entries[ROOM];
    ev_catalog catalog;
    ev_handler handler;
    ev_fold folds[ROOM];
    ev_selector selector;
    ev_module module;
    ev_instance instances[ROOM];
    ev_subsystem subsystems[ROOM];
    ev_kind_ref refs[ROOM];
    ev_system system;
    const ev_system *systems[SYSTEMS];
    ev_application application;
    evhost_config host;
} plant_app;

static press_payload press = {.action = {.conn = CONN, .bytes = sizeof press_line - 1}};
static const uint64_t new_payload = 1;
static const ev_field new_fields[] = {{.name = "presses", .scalar = EV_U64, .offset = 0, .count = 1}};
static const ev_entry new_entry = {.name = "screen.planted",
                                   .border = EV_EXTERNAL,
                                   .use = EV_CONSUMED,
                                   .fixed_bytes = sizeof(uint64_t),
                                   .fields = new_fields,
                                   .field_count = 1};
static const ev_field text_fields[] = {
    {.name = "bytes", .scalar = EV_U32, .role = EV_TAIL_PART, .offset = 0, .count = 1},
    {.name = "reserved", .scalar = EV_U8, .role = EV_RESERVED, .offset = sizeof(uint32_t), .count = sizeof(uint32_t)}};
static const ev_entry text_entry = {.name = "screen.text",
                                    .border = EV_INTERNAL,
                                    .use = EV_CONSUMED,
                                    .fixed_bytes = sizeof(plant_text),
                                    .fields = text_fields,
                                    .field_count = 2,
                                    .tail = EV_TAIL_TEXT,
                                    .tail_max_bytes = TEXT_MOST};
static const ev_emit text_emits[] = {{.kind = SCREEN_UI_VIEWER + 1, .most = 1, .entry = &text_entry}};
static uint32_t text_bytes;
static plant_app app;
static plant_world world;
static unsigned char cut_file[CUT_ROOM];

const evhost_input check_plant_press = {.system = FACTORY_TASK,
                                        .kind = SCREEN_UI_ACTION,
                                        .len = offsetof(press_payload, line) + sizeof press_line - 1,
                                        .payload = &press};
const evhost_input check_plant_new = {
    .system = FACTORY_TASK, .kind = SCREEN_UI_VIEWER + 1, .len = sizeof new_payload, .payload = &new_payload};

static void put_pressed(ev_out *out, uint64_t conn) {
    const screen_pressed pressed = {.conn = conn, .button = SCREEN_BUTTON_ADD};
    unsigned char *place = ev_reserve(out, SCREEN_PRESSED, sizeof pressed);
    if (place == NULL) return;
    memcpy(place, &pressed, sizeof pressed);
    ev_commit(out);
}

static void press_elsewhere(const ev_view *view, const ev_head *head, const unsigned char *payload, ev_out *out) {
    (void)view;
    (void)head;
    (void)payload;
    put_pressed(out, OTHER_CONN);
}

static void say_text(const ev_view *view, const ev_head *head, const unsigned char *payload, ev_out *out) {
    const plant_text text = {.bytes = text_bytes};
    unsigned char *place = ev_reserve(out, SCREEN_UI_VIEWER + 1, sizeof text + text_bytes);
    (void)view;
    (void)head;
    (void)payload;
    if (place == NULL) return;
    memcpy(place, &text, sizeof text);
    memset(place + sizeof text, 'a', text_bytes);
    ev_commit(out);
}

static void ask_blob(const ev_view *view, const ev_head *head, const unsigned char *payload, ev_out *out) {
    uint32_t bytes = 0;
    (void)head;
    if (ev_view_blob(view, payload, &bytes) != NULL || bytes == 0u) put_pressed(out, CONN);
}

static void fold_nothing(void *state, const ev_head *head, const unsigned char *payload) {
    (void)state;
    (void)head;
    (void)payload;
}

static void copy_parts(void) {
    memset(&app, 0, sizeof app);
    app.host = factory_host;
    app.application = factory_application;
    app.system = factory_system;
    app.module = screen_press_module;
    app.selector = app.module.selectors[0];
    app.handler = app.module.handlers[0];
    app.catalog = factory_screen_catalog;
}

static void copy_rows(void) {
    memcpy(app.systems, app.application.systems, app.application.system_count * sizeof app.systems[0]);
    memcpy(app.subsystems, app.system.subsystems, app.system.subsystem_count * sizeof app.subsystems[0]);
    memcpy(app.instances, app.subsystems[SCREEN].instances, app.subsystems[SCREEN].instance_count * sizeof app.instances[0]);
    memcpy(app.folds, app.selector.folds, app.selector.fold_count * sizeof app.folds[0]);
    memcpy(app.entries, app.catalog.entries, app.catalog.entry_count * sizeof app.entries[0]);
    memcpy(app.refs, app.system.inputs, app.system.input_count * sizeof app.refs[0]);
}

static void join_parts(void) {
    app.selector.folds = app.folds;
    app.module.selectors = &app.selector;
    app.module.handlers = &app.handler;
    app.catalog.entries = app.entries;
    app.instances[0].module = &app.module;
    app.subsystems[SCREEN].instances = app.instances;
    app.subsystems[SCREEN].catalog = &app.catalog;
    app.system.subsystems = app.subsystems;
    app.system.inputs = app.refs;
    app.systems[FACTORY_TASK] = &app.system;
    app.application.systems = app.systems;
    app.host.application = &app.application;
}

const evhost_config *check_plant_other_field(void) {
    copy_parts();
    copy_rows();
    app.handler.handle = press_elsewhere;
    join_parts();
    return &app.host;
}

const evhost_config *check_plant_new_kind(void) {
    copy_parts();
    copy_rows();
    app.entries[app.catalog.entry_count] = &new_entry;
    app.catalog.entry_count++;
    app.folds[app.selector.fold_count] =
        (ev_fold){.kind = SCREEN_UI_VIEWER + 1, .least = sizeof(uint64_t), .entry = &new_entry, .fold = fold_nothing};
    app.selector.fold_count++;
    app.refs[app.system.input_count] = (ev_kind_ref){SCREEN_UI_VIEWER + 1, &new_entry};
    app.system.input_count++;
    join_parts();
    return &app.host;
}

const evhost_config *check_plant_text(uint32_t bytes) {
    copy_parts();
    copy_rows();
    app.entries[app.catalog.entry_count] = &text_entry;
    app.catalog.entry_count++;
    app.folds[app.selector.fold_count] =
        (ev_fold){.kind = SCREEN_UI_VIEWER + 1, .least = sizeof(plant_text), .entry = &text_entry, .fold = fold_nothing};
    app.selector.fold_count++;
    app.handler.emits = text_emits;
    app.handler.emit_count = 1;
    app.handler.handle = say_text;
    text_bytes = bytes;
    join_parts();
    return &app.host;
}

const evhost_config *check_plant_asks_blob(void) {
    copy_parts();
    copy_rows();
    app.handler.handle = ask_blob;
    join_parts();
    return &app.host;
}

static int64_t make_nothing(void *context, const char *path, unsigned mode) {
    (void)context;
    (void)path;
    (void)mode;
    return -ENOENT;
}

bool check_plant_has_blobs(const check_plant *plant) {
    static posix_fs_sys_t calls;
    posix_fs_t files;
    bool there;
    calls = posix_fs_sys_libc;
    calls.mkdir = make_nothing;
    there = posix_fs_open(&files, &calls, NULL, (posix_fs_dir_t){plant->blobs, FOLDER_MODE}) == PORTS_KFS_OK;
    posix_fs_close(&files);
    return there;
}

bool check_plant_cut(const check_plant *plant, uint32_t bytes) {
    const core_str_t name = core_str_from_cstr("events.raw");
    posix_fs_t files;
    ports_kfs_t port;
    size_t used = 0;
    bool good;
    if (posix_fs_open(&files, &posix_fs_sys_libc, NULL, (posix_fs_dir_t){plant->folder, FOLDER_MODE}) != PORTS_KFS_OK) return false;
    port = posix_fs_port(&files);
    good = port.ops->read_all(port.ctx, name, (ports_room_t){cut_file, sizeof cut_file}, &used) == PORTS_KFS_OK && used > bytes &&
           port.ops->replace(port.ctx, name, (ports_bytes_t){cut_file, used - bytes}, FILE_MODE) == PORTS_KFS_OK;
    posix_fs_close(&files);
    return good;
}

bool check_plant_begin(check_plant *plant) {
    const char *base = getenv("TMPDIR");
    (void)snprintf(plant->folder, sizeof plant->folder, "%s/factory-check-XXXXXX", base != NULL ? base : "/tmp");
    if (mkdtemp(plant->folder) == NULL) return false;
    return snprintf(plant->blobs, sizeof plant->blobs, "%s/blobs", plant->folder) > 0;
}

static ports_lock_err_t take_lock(void *context, core_str_t key, uint64_t deadline) {
    bool *locked = context;
    (void)key;
    (void)deadline;
    if (*locked) return PORTS_LOCK_E_BUSY;
    *locked = true;
    return PORTS_LOCK_OK;
}

static ports_lock_err_t give_lock(void *context) {
    bool *locked = context;
    *locked = false;
    return PORTS_LOCK_OK;
}

static bool has_lock(void *context) {
    const bool *locked = context;
    return *locked;
}

static bool send_nothing(const evhost_outlet *outlet, const evhost_delivery *delivery) {
    (void)outlet;
    (void)delivery;
    return true;
}

static void fill_world(evhost_config *config) {
    static const ports_lock_ops_t lock = {.acquire = take_lock, .release = give_lock, .held = has_lock};
    config->files = posix_fs_port(&world.files);
    config->file_name = core_str_from_cstr("events.raw");
    config->lock = (ports_lock_t){.ops = &lock, .ctx = &world.locked};
    config->lock_key = config->file_name;
    config->wall = posix_wall_port(&world.clock);
    config->random = prand_port();
    config->outlet = (evhost_outlet){.context = NULL, .deliver = send_nothing};
    config->guard = &world.guard;
    config->refusal_limit = REFUSALS;
    config->reserve_bytes = evhost_drain_bytes(config);
}

static bool open_world(const check_plant *plant, const evhost_config *host) {
    evhost_config config = *host;
    memset(&world, 0, sizeof world);
    memcpy(press.line, press_line, sizeof press.line);
    if (!posix_clock_init_real(&world.clock)) return false;
    if (posix_fs_open(&world.files, &posix_fs_sys_libc, NULL, (posix_fs_dir_t){plant->folder, FOLDER_MODE}) != PORTS_KFS_OK) return false;
    fill_world(&config);
    return evhost_open(&world.host, &config, &world.report) == EVHOST_OK;
}

static bool run_all(void) {
    evhost_ran ran;
    evhost_rc result = EVHOST_OK;
    while (result == EVHOST_OK) result = evhost_run(&world.host, &ran);
    return result == EVHOST_IDLE;
}

bool check_plant_record(const check_plant *plant, const check_plant_file *file) {
    bool good = open_world(plant, file->host) && run_all();
    for (uint32_t index = 0; index < file->input_count && good; index++) {
        good = evhost_push(&world.host, &file->inputs[index]) == EVHOST_OK && run_all();
    }
    evhost_close(&world.host);
    posix_fs_close(&world.files);
    return good;
}

bool check_plant_blob(const check_plant *plant, const char *name, const char *text) {
    posix_fs_t files;
    ports_kfs_t port;
    bool good;
    if (posix_fs_open(&files, &posix_fs_sys_libc, NULL, (posix_fs_dir_t){plant->blobs, FOLDER_MODE}) != PORTS_KFS_OK) return false;
    port = posix_fs_port(&files);
    good = port.ops->replace(port.ctx, core_str_from_cstr(name), (ports_bytes_t){text, strlen(text)}, FILE_MODE) == PORTS_KFS_OK;
    posix_fs_close(&files);
    return good;
}
