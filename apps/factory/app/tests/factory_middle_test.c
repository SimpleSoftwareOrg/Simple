#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>
#include <string.h>

#include "apps/factory/app/factory_app.h"
#include "ctest/ctest.h"
#include "lib/mod/declare/declare.h"
#include "lib/mod/declare/catalog/declare_catalog.h"
#include "lib/rt/evreplay/evreplay.h"
#include "lib/sim/simclock/simclock.h"
#include "lib/sim/simfs/simfs.h"
#include "lib/sim/simrng/simrng.h"

enum {
    MIDDLE_FILES = 4,
    MIDDLE_DATA_BYTES = 33554432,
    MIDDLE_STORAGE_BYTES = MIDDLE_DATA_BYTES + 65536,
    MIDDLE_MEMORY_BYTES = 25165824,
    MIDDLE_KINDS = FACTORY_PLAN_KINDS + 8,
    MIDDLE_REFS = FACTORY_PLAN_REFS + 8,
    MIDDLE_INSTANCES = FACTORY_PLAN_INSTANCES + 1,
    MIDDLE_ROUTES = 32,
    MIDDLE_AT = 4,
    MIDDLE_REFUSALS = 8,
    MIDDLE_RUNS_MOST = 1000,
    MIDDLE_WALL_SECONDS = 1700000000,
    LATER = FACTORY_SYSTEMS,
    LATER_ROW = EV_SCOPE_FOREIGN * EV_SCOPE_KINDS,
    LATER_STEP_BYTES = 65536,
    TOOLS_MOST = 64
};

typedef struct later_rows {
    uint64_t count;
} later_rows;

static evhost host;
static evhost_report opened;
static evreplay replay;
static simfs_t files;
static simclock_t wall;
static simrng_t numbers;
static rawfile_guard guard;
static bool locked;
static later_rows later_state;
static ev_route middle_routes[MIDDLE_ROUTES];
static const ev_system *middle_systems[FACTORY_SYSTEMS + 1];
static ev_application middle;
static declare_tool taken_tools[TOOLS_MOST];
static declare_state refused_declared;
static ev_instance refused_instances[EV_MAX_INSTANCES];
static ev_subsystem refused_parts[EV_MAX_SUBSYSTEMS];
static ev_system refused_task;
static const ev_system *refused_systems[FACTORY_SYSTEMS];
static ev_application refused;
static _Alignas(8) evplan_kind kinds[MIDDLE_KINDS];
static _Alignas(8) evplan_ref refs[MIDDLE_REFS];
static _Alignas(8) evplan_instance instances[MIDDLE_INSTANCES];
static _Alignas(16) unsigned char memory[MIDDLE_MEMORY_BYTES];
static _Alignas(16) unsigned char storage[MIDDLE_STORAGE_BYTES];

static void count_row(void *state, const ev_head *head, const unsigned char *payload) {
    later_rows *rows = state;
    (void)head;
    (void)payload;
    rows->count++;
}

static const ev_fold later_folds[] = {
    {.kind = LATER_ROW, .least = sizeof(declare_row), .entry = &declare_row_entry, .fold = count_row}};
static const ev_selector later_selectors[] = {
    {.name = "rows.later", .bytes = sizeof(later_rows), .folds = later_folds, .fold_count = 1}};
static const ev_module later_module = {.name = "rows.later", .selectors = later_selectors, .selector_count = 1,
                                       .state_bytes = sizeof(later_rows)};
static const ev_instance later_instance = {.module = &later_module, .state = &later_state, .state_bytes = sizeof(later_rows)};
static const ev_field later_fields[] = {{.name = "value", .scalar = EV_U64, .count = 1}};
static const ev_entry later_mark = {.name = "rows.mark", .border = EV_INTERNAL, .use = EV_RECORDED_ONLY,
                                    .fixed_bytes = sizeof(uint64_t), .fields = later_fields, .field_count = 1};
static const ev_entry *const later_own[] = {&later_mark};
static const ev_entry *const later_given[] = {&declare_row_entry};
static const ev_catalog later_catalog = {.name = "later.rows", .scope = 1, .entries = later_own, .entry_count = 1};
static const ev_catalog later_foreign = {.name = "later.foreign", .scope = EV_SCOPE_FOREIGN, .entries = later_given,
                                         .entry_count = 1};
static const ev_subsystem later_subsystem = {.name = "rows", .catalog = &later_catalog, .instances = &later_instance,
                                             .instance_count = 1};
static const ev_system later_system = {.name = "later", .subsystems = &later_subsystem, .subsystem_count = 1,
                                       .foreign = &later_foreign, .step_bytes = LATER_STEP_BYTES};

static ports_lock_err_t lock_acquire(void *context, core_str_t key, uint64_t deadline) {
    bool *held = context;
    (void)key;
    (void)deadline;
    *held = true;
    return PORTS_LOCK_OK;
}

static ports_lock_err_t lock_release(void *context) {
    bool *held = context;
    *held = false;
    return PORTS_LOCK_OK;
}

static bool lock_held(void *context) {
    const bool *held = context;
    return *held;
}

static const ports_lock_ops_t lock_ops = {.acquire = lock_acquire, .release = lock_release, .held = lock_held};

static bool take_outlet(const evhost_outlet *outlet, const evhost_delivery *delivery) {
    (void)outlet;
    (void)delivery;
    return true;
}

static void add_a_name_that_is_taken(declare_table *table) {
    if (table->tool_count == 0 || table->tool_count >= TOOLS_MOST) return;
    memcpy(taken_tools, table->tools, table->tool_count * sizeof taken_tools[0]);
    taken_tools[table->tool_count] = taken_tools[0];
    table->tools = taken_tools;
    table->tool_count++;
}

static const ev_application *today_with_a_refused_row(void) {
    const ev_system *task = factory_application.systems[FACTORY_TASK];
    const ev_subsystem *asking = &task->subsystems[0];
    memcpy(refused_parts, task->subsystems, task->subsystem_count * sizeof refused_parts[0]);
    memcpy(refused_instances, asking->instances, asking->instance_count * sizeof refused_instances[0]);
    for (uint16_t index = 0; index < asking->instance_count; index++) {
        if (refused_instances[index].module != &declare_module) continue;
        memcpy(&refused_declared, refused_instances[index].initial, sizeof refused_declared);
        add_a_name_that_is_taken(&refused_declared.table);
        refused_instances[index].initial = &refused_declared;
    }
    refused_parts[0].instances = refused_instances;
    refused_task = *task;
    refused_task.subsystems = refused_parts;
    memcpy(refused_systems, factory_application.systems, sizeof refused_systems);
    refused_systems[FACTORY_TASK] = &refused_task;
    refused = factory_application;
    refused.systems = refused_systems;
    return &refused;
}

static void put_route_at(uint16_t place, const ev_route *route) {
    const ev_application *today = today_with_a_refused_row();
    middle = *today;
    memcpy(middle_routes, today->routes, place * sizeof *route);
    middle_routes[place] = *route;
    memcpy(middle_routes + place + 1u, today->routes + place, (size_t)(today->route_count - place) * sizeof *route);
    middle.routes = middle_routes;
    middle.route_count++;
}

static const ev_application *with_a_later_system(void) {
    static const ev_route added = {.from = FACTORY_TASK, .from_kind = TASK_DECLARE_ROW, .into = LATER,
                                   .into_kind = LATER_ROW, .entry = &declare_row_entry};
    put_route_at(MIDDLE_AT, &added);
    memcpy(middle_systems, refused_systems, FACTORY_SYSTEMS * sizeof middle_systems[0]);
    middle_systems[LATER] = &later_system;
    middle.systems = middle_systems;
    middle.system_count++;
    return &middle;
}

static const ev_application *with_two_names(bool swapped) {
    static const ev_route added[] = {
        {.from = FACTORY_TASK, .from_kind = TASK_DECLARE_ROW, .into = LATER, .into_kind = LATER_ROW, .entry = &declare_row_entry},
        {.from = FACTORY_TASK, .from_kind = RUN_DECLARE_ROW, .into = LATER, .into_kind = LATER_ROW, .entry = &declare_row_entry}};
    const ev_application *newer = with_a_later_system();
    uint16_t last = factory_application.route_count;
    memcpy(middle_routes, factory_application.routes, last * sizeof middle_routes[0]);
    middle_routes[last] = added[swapped ? 1 : 0];
    middle_routes[last + 1] = added[swapped ? 0 : 1];
    middle.route_count++;
    return newer;
}

static bool begin(void) {
    memset(&guard, 0, sizeof guard);
    locked = false;
    simclock_init(&wall, 1);
    simclock_wall_set(&wall, MIDDLE_WALL_SECONDS, 0);
    simrng_seed(&numbers, 1);
    return simfs_init(&files, (simfs_storage){storage, sizeof storage}, MIDDLE_FILES, MIDDLE_DATA_BYTES);
}

static bool open_as(const ev_application *application) {
    evhost_config config = factory_host;
    config.application = application;
    config.tables = (evplan_tables){.kinds = kinds, .kind_cap = MIDDLE_KINDS, .refs = refs, .ref_cap = MIDDLE_REFS,
                                    .instances = instances, .instance_cap = MIDDLE_INSTANCES};
    config.memory.bytes = memory;
    config.memory.size = sizeof memory;
    config.files = simfs_port(&files);
    config.lock = (ports_lock_t){.ops = &lock_ops, .ctx = &locked};
    config.file_name = core_str_from_cstr("events");
    config.lock_key = core_str_from_cstr("events.lock");
    config.wall = simclock_wall_port(&wall);
    config.random = simrng_port(&numbers);
    config.outlet = (evhost_outlet){.deliver = take_outlet};
    config.guard = &guard;
    config.refusal_limit = MIDDLE_REFUSALS;
    config.reserve_bytes = evhost_drain_bytes(&config);
    return evhost_open(&host, &config, &opened) == EVHOST_OK;
}

static bool drain(void) {
    evhost_rc result = EVHOST_OK;
    for (uint32_t run = 0; run < MIDDLE_RUNS_MOST && result == EVHOST_OK; run++) result = evhost_run(&host, NULL);
    return result == EVHOST_IDLE;
}

static bool replays_as(const ev_application *application, bool newer_file) {
    evreplay_report report;
    evreplay_config config = {.application = application, .files = simfs_port(&files), .guard = &guard,
                              .file_name = {.ptr = "events", .len = 6}, .memory = memory, .memory_bytes = sizeof memory,
                              .scratch = factory_host.scratch, .scratch_bytes = factory_host.scratch_bytes,
                              .group_bytes = factory_host.group_bytes, .window_bytes = factory_host.window_bytes};
    config.fold_only = newer_file;
    config.tables = (evplan_tables){.kinds = kinds, .kind_cap = MIDDLE_KINDS, .refs = refs, .ref_cap = MIDDLE_REFS,
                                    .instances = instances, .instance_cap = MIDDLE_INSTANCES};
    return evreplay_run(&replay, &config, &report) == EVREPLAY_SAME;
}

static uint64_t leave_undelivered(ctest_t *test, const ev_application *application) {
    uint64_t left;
    CHECK(test, open_as(application));
    left = evlink_pending(&host.links, FACTORY_FRONT);
    evhost_close(&host);
    CHECK(test, replays_as(application, opened.future_systems > 0u));
    return left;
}

static void deliver_all(ctest_t *test, const ev_application *application) {
    CHECK(test, open_as(application));
    CHECK(test, evlink_pending(&host.links, FACTORY_FRONT) > 0u);
    CHECK(test, drain());
    CHECK_EQ_U64(test, evlink_pending(&host.links, FACTORY_FRONT), 0);
    CHECK_EQ_U64(test, evlink_pending(&host.links, FACTORY_TASK), 0);
    evhost_close(&host);
    CHECK(test, replays_as(application, opened.future_systems > 0u));
}

static void t_a_route_in_the_middle_opens_an_older_file(ctest_t *test) {
    const ev_application *newer = with_a_later_system();
    CHECK(test, begin());
    CHECK(test, leave_undelivered(test, today_with_a_refused_row()) > 0u);
    deliver_all(test, newer);
    CHECK(test, later_state.count > 0u);
    CHECK(test, leave_undelivered(test, newer) > 0u);
    deliver_all(test, today_with_a_refused_row());
    CHECK_EQ_U64(test, opened.future_systems, 1);
    (void)leave_undelivered(test, newer);
    CHECK_EQ_U64(test, opened.future_systems, 0);
}

static const ev_application *before_the_first_route(void) {
    const ev_application *newer = with_a_later_system();
    uint16_t place = MIDDLE_AT + 1;
    middle.route_count--;
    memmove(middle_routes + place, middle_routes + place + 1u, (size_t)(middle.route_count - place) * sizeof middle_routes[0]);
    return newer;
}

static void t_a_route_between_known_ones_does_not_go_back(ctest_t *test) {
    CHECK(test, begin());
    CHECK(test, leave_undelivered(test, before_the_first_route()) > 0u);
    deliver_all(test, with_a_later_system());
    CHECK(test, !open_as(before_the_first_route()));
    CHECK_EQ_I64(test, opened.result, EVHOST_LINKS);
    CHECK_EQ_I64(test, opened.links, EVLINK_UNSAFE);
}

static void t_two_names_added_at_once(ctest_t *test) {
    CHECK(test, begin());
    CHECK(test, leave_undelivered(test, today_with_a_refused_row()) > 0u);
    deliver_all(test, with_two_names(false));
    CHECK(test, later_state.count > 0u);
    CHECK(test, leave_undelivered(test, with_two_names(false)) > 0u);
    deliver_all(test, with_two_names(true));
    (void)leave_undelivered(test, with_two_names(false));
}

CTEST_SUITE("factory_middle",
            {"two_names_added_at_once", t_two_names_added_at_once},
            {"a_route_in_the_middle_opens_an_older_file", t_a_route_in_the_middle_opens_an_older_file},
            {"a_route_between_known_ones_does_not_go_back", t_a_route_between_known_ones_does_not_go_back})
