#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>
#include <string.h>

#include "ctest/ctest.h"
#include "lib/drv/root/tests/fixture.h"
#include "lib/mod/clock/catalog/clock_catalog.h"
#include "lib/mod/endpoints/endpoints.h"
#include "lib/mod/http/catalog/http_catalog.h"
#include "lib/mod/io/catalog/io_catalog.h"
#include "lib/mod/outcall/catalog/outcall_catalog.h"
#include "lib/mod/signin/catalog/signin_catalog.h"
#include "lib/sim/hostsim/hostsim.h"

enum {
    CUSTOM_DRIVER_ID = 9,
    CUSTOM_DRIVER_SLOT = 7,
    CUSTOM_SOCKET_SLOT = 8,
    CUSTOM_DRIVER_COUNT = 9,
    CUSTOM_STEP_BYTES = 16 * EV_MAX_EVENT_BYTES,
    CUSTOM_INBOX_BYTES = 16 * EV_MAX_EVENT_BYTES,
    CUSTOM_INBOX_INPUTS = 2,
    CUSTOM_MEMORY_BYTES = 4 * 1024 * 1024,
    CUSTOM_SCRATCH_BYTES = 64 * 1024,
    CUSTOM_TABLE_KINDS = 64,
    CUSTOM_TABLE_REFS = 64,
    CUSTOM_TABLE_INSTANCES = 4,
    CUSTOM_BLOCK_BYTES = 512,
    CUSTOM_GROUP_STEPS = 8,
    CUSTOM_BINDINGS = 7,
    CUSTOM_TICK = EV_SCOPE_KINDS + 0,
    CUSTOM_LINE = EV_SCOPE_KINDS + 1,
    CUSTOM_STORED = EV_SCOPE_KINDS + 2,
    CUSTOM_RECEIVED = EV_SCOPE_KINDS + 3,
    CUSTOM_REFUSED = EV_SCOPE_KINDS + 4,
    CUSTOM_CLOSED = EV_SCOPE_KINDS + 5,
    CUSTOM_SEND = EV_SCOPE_KINDS + 6,
    CUSTOM_ISSUER = EV_SCOPE_KINDS + 7,
    CUSTOM_REQUEST = EV_SCOPE_KINDS + 8,
    CUSTOM_ANSWERED = EV_SCOPE_KINDS + 9,
    CUSTOM_NOTE = EV_SCOPE_KINDS + 10
};

typedef struct custom_state {
    endpoints_state table;
    signin_store keys;
} custom_state;

typedef struct custom_fake {
    uint32_t starts;
    uint32_t turns;
    uint32_t taken;
} custom_fake;

typedef struct custom_room {
    evplan_kind kinds[CUSTOM_TABLE_KINDS];
    evplan_ref refs[CUSTOM_TABLE_REFS];
    evplan_instance instances[CUSTOM_TABLE_INSTANCES];
    _Alignas(16) unsigned char memory[CUSTOM_MEMORY_BYTES];
    _Alignas(16) unsigned char scratch[CUSTOM_SCRATCH_BYTES];
} custom_room;

static custom_fake fake_state;
static custom_state desk_state;
static custom_room room;
static hostsim sim;
static root_driver_spec custom_table[DRVLOOP_DRIVERS + 1];

static const custom_state desk_initial = {
    .table = {.rows = {.endpoint_count = 1,
                       .endpoints = {{.path = "/mcp", .path_bytes = 4, .verbs = 1, .serve = ENDPOINTS_SERVE_MCP,
                                      .accepted = 1}}}}};

static const ev_entry *const desk_entries[] = {
    &clock_tick_entry,  &io_line_entry,       &io_blob_stored_entry, &http_received_entry,
    &http_refused_entry, &http_closed_entry,  &http_send_entry,      &signin_issuer_entry,
    &outcall_request_entry, &outcall_answered_entry, &signin_keys_wanted_entry};

static const ev_catalog *const desk_libraries[] = {&clock_library, &io_library, &http_library, &signin_library,
                                                   &outcall_library};
static const ev_catalog desk_catalog = {.name = "front.desk", .scope = 1, .entries = desk_entries,
                                        .entry_count = sizeof desk_entries / sizeof desk_entries[0],
                                        .libraries = desk_libraries,
                                        .library_count = sizeof desk_libraries / sizeof desk_libraries[0]};

static void on_received(const ev_view *view, const ev_head *head, const unsigned char *payload, ev_out *out) {
    static const char body[] = "HTTP/1.1 200 OK\r\nContent-Length: 11\r\n\r\n{\"ok\":true}";
    http_received received;
    http_send reply;
    signin_keys_wanted note;
    unsigned char *bytes;
    (void)view;
    (void)head;
    memcpy(&received, payload, sizeof received);
    memset(&note, 0, sizeof note);
    note.reason = SIGNIN_UNKNOWN_KEY;
    bytes = ev_reserve(out, CUSTOM_NOTE, (uint32_t)sizeof note);
    if (bytes != NULL) {
        memcpy(bytes, &note, sizeof note);
        ev_commit(out);
    }
    memset(&reply, 0, sizeof reply);
    reply.conn = received.conn;
    reply.total = (uint32_t)(sizeof body - 1u);
    reply.bytes = reply.total;
    reply.last = 1;
    bytes = ev_reserve(out, CUSTOM_SEND, (uint32_t)(sizeof reply + reply.bytes));
    if (bytes != NULL) {
        memcpy(bytes, &reply, sizeof reply);
        memcpy(bytes + sizeof reply, body, reply.bytes);
        ev_commit(out);
    }
}

static const ev_emit received_emits[] = {{.kind = CUSTOM_NOTE, .most = 1, .entry = &signin_keys_wanted_entry},
                                         {.kind = CUSTOM_SEND, .most = 1, .entry = &http_send_entry}};

static const ev_handler desk_handlers[] = {
    {.kind = CUSTOM_RECEIVED, .least = sizeof(http_received), .entry = &http_received_entry,
     .handle = on_received, .emits = received_emits, .emit_count = 2}};

static void no_fold(void *state, const ev_head *head, const unsigned char *payload) {
    (void)state;
    (void)head;
    (void)payload;
}

static const ev_fold desk_folds[] = {
    {.kind = CUSTOM_TICK, .least = sizeof(clock_tick), .entry = &clock_tick_entry, .fold = no_fold},
    {.kind = CUSTOM_RECEIVED, .least = sizeof(http_received), .entry = &http_received_entry, .fold = no_fold},
    {.kind = CUSTOM_REFUSED, .least = sizeof(http_refused), .entry = &http_refused_entry, .fold = no_fold},
    {.kind = CUSTOM_CLOSED, .least = sizeof(http_closed), .entry = &http_closed_entry, .fold = no_fold},
    {.kind = CUSTOM_ISSUER, .least = sizeof(signin_issuer), .entry = &signin_issuer_entry, .fold = no_fold},
    {.kind = CUSTOM_ANSWERED, .least = sizeof(outcall_answered), .entry = &outcall_answered_entry, .fold = no_fold},
    {.kind = CUSTOM_STORED, .least = sizeof(io_blob_stored), .entry = &io_blob_stored_entry, .fold = no_fold}};

static const ev_selector desk_selectors[] = {
    {.name = "desk.table", .offset = offsetof(custom_state, table), .bytes = sizeof(endpoints_state),
     .folds = desk_folds, .fold_count = sizeof desk_folds / sizeof desk_folds[0]},
    {.name = "desk.keys", .offset = offsetof(custom_state, keys), .bytes = sizeof(signin_store)}};

static const ev_module desk_module = {.name = "desk.custom", .handlers = desk_handlers, .handler_count = 1,
                                      .selectors = desk_selectors, .selector_count = 2,
                                      .state_bytes = sizeof(custom_state)};

static const ev_instance desk_instances[] = {
    {.module = &desk_module, .state = &desk_state, .initial = &desk_initial, .state_bytes = sizeof(custom_state)}};

static const ev_subsystem custom_subsystems[] = {
    {.name = "desk", .catalog = &desk_catalog, .instances = desk_instances, .instance_count = 1}};

static const ev_kind_ref custom_inputs[] = {
    {.kind = CUSTOM_TICK, .entry = &clock_tick_entry},
    {.kind = CUSTOM_RECEIVED, .entry = &http_received_entry},
    {.kind = CUSTOM_REFUSED, .entry = &http_refused_entry},
    {.kind = CUSTOM_CLOSED, .entry = &http_closed_entry},
    {.kind = CUSTOM_ISSUER, .entry = &signin_issuer_entry},
    {.kind = CUSTOM_ANSWERED, .entry = &outcall_answered_entry},
    {.kind = CUSTOM_STORED, .entry = &io_blob_stored_entry}};

static const ev_kind_ref custom_outlets[] = {
    {.kind = CUSTOM_SEND, .entry = &http_send_entry},
    {.kind = CUSTOM_RECEIVED, .entry = &http_received_entry},
    {.kind = CUSTOM_LINE, .entry = &io_line_entry},
    {.kind = CUSTOM_REQUEST, .entry = &outcall_request_entry},
    {.kind = CUSTOM_REFUSED, .entry = &http_refused_entry},
    {.kind = CUSTOM_NOTE, .entry = &signin_keys_wanted_entry}};

static const ev_system custom_front = {
    .name = "front", .subsystems = custom_subsystems, .subsystem_count = 1,
    .inputs = custom_inputs, .input_count = sizeof custom_inputs / sizeof custom_inputs[0],
    .outlets = custom_outlets, .outlet_count = sizeof custom_outlets / sizeof custom_outlets[0],
    .step_bytes = CUSTOM_STEP_BYTES, .inbox_bytes = CUSTOM_INBOX_BYTES, .inbox_inputs = CUSTOM_INBOX_INPUTS};

static const ev_system *const custom_systems[] = {&custom_front};
static const ev_application custom_app = {.name = "customdemo", .systems = custom_systems, .system_count = 1};

static const root_binding custom_bindings[CUSTOM_BINDINGS] = {
    {.system = 0, .kind = CUSTOM_SEND, .driver = ROOT_DRIVER_SOCKET},
    {.system = 0, .kind = CUSTOM_RECEIVED, .driver = ROOT_DRIVER_SOCKET},
    {.system = 0, .kind = CUSTOM_REFUSED, .driver = ROOT_DRIVER_SOCKET},
    {.system = 0, .kind = CUSTOM_LINE, .driver = ROOT_DRIVER_CONSOLE},
    {.system = 0, .kind = CUSTOM_REQUEST, .reply = CUSTOM_ANSWERED, .driver = ROOT_DRIVER_HTTPS},
    {.system = 0, .kind = CUSTOM_TICK, .driver = ROOT_DRIVER_CLOCK},
    {.system = 0, .kind = CUSTOM_NOTE, .driver = CUSTOM_DRIVER_ID}};

static bool fake_start(const root_crew *crew) {
    (void)crew;
    fake_state.starts++;
    return true;
}

static bool fake_take(void *self, const evhost_delivery *delivery) {
    custom_fake *fake = self;
    (void)delivery;
    fake->taken++;
    return true;
}

static uint32_t fake_idle(const void *self) {
    (void)self;
    return DRVLOOP_WAIT_MAX_MS;
}

static void fake_turn(void *self, const drv_turn *turn) {
    custom_fake *fake = self;
    (void)turn;
    fake->turns++;
}

static bool fake_busy(const void *self) {
    (void)self;
    return false;
}

static const drv_ops fake_ops = {.take = fake_take, .idle_ms = fake_idle, .turn = fake_turn, .busy = fake_busy};

static drv fake_port(const root_crew *crew) {
    (void)crew;
    return (drv){.self = &fake_state, .ops = &fake_ops};
}

static bool fake_wire(root_wiring *wiring, const ev_system *system, const root_wish *wish) {
    if (root_entry_of(system, wish->kind) != &signin_keys_wanted_entry) return false;
    if (wiring->binding_count >= DRVLOOP_BINDINGS) return false;
    wiring->bindings[wiring->binding_count] = (drv_binding){.system = wish->system, .kind = wish->kind,
                                                            .driver = wish->slot};
    wiring->binding_count++;
    return true;
}

static uint8_t build_drivers(uint8_t total) {
    uint8_t base_count = 0;
    const root_driver_spec *base = root_default_drivers(&base_count);
    memset(custom_table, 0, sizeof custom_table);
    memcpy(custom_table, base, base_count * sizeof base[0]);
    for (uint8_t index = 0; index < base_count; index++) {
        if (custom_table[index].driver_id == ROOT_DRIVER_SOCKET) custom_table[index].slot = (uint8_t)(total - 1u);
    }
    for (uint8_t index = base_count; index < total; index++) {
        custom_table[index] = (root_driver_spec){.driver_id = (uint8_t)(index + 1u), .slot = (uint8_t)(index - 1u),
                                                 .start = fake_start, .port = fake_port, .wire = fake_wire};
    }
    return total;
}

static uint8_t build_base_table(void) {
    uint8_t base_count = 0;
    const root_driver_spec *base = root_default_drivers(&base_count);
    memset(custom_table, 0, sizeof custom_table);
    memcpy(custom_table, base, base_count * sizeof base[0]);
    return base_count;
}

static int32_t run_table(const root_driver_spec *table, uint8_t count) {
    const char *const words[] = {"demo", "serve", "--dir", "/srv/demo", "--port", "8080",
                                 "--credentials", "/etc/demo/credentials"};
    root_fx_reset();
    fx_config.drivers = table;
    fx_config.driver_count = count;
    return fx_run_words(words, (int32_t)(sizeof words / sizeof words[0]));
}

static void init_custom_hosting(evhost_config *hosting) {
    memset(&fake_state, 0, sizeof fake_state);
    memset(&desk_state, 0, sizeof desk_state);
    memset(&room, 0, sizeof room);
    memset(hosting, 0, sizeof *hosting);
    hosting->application = &custom_app;
    hosting->tables = (evplan_tables){room.kinds, CUSTOM_TABLE_KINDS, room.refs, CUSTOM_TABLE_REFS,
                                      room.instances, CUSTOM_TABLE_INSTANCES};
    hosting->memory = (evhost_memory){.bytes = room.memory, .size = sizeof room.memory};
    hosting->scratch = room.scratch;
    hosting->scratch_bytes = sizeof room.scratch;
    hosting->group_bytes = CUSTOM_STEP_BYTES;
    hosting->window_bytes = RAWFILE_MIN_WINDOW_BYTES;
    hosting->block_bytes = CUSTOM_BLOCK_BYTES;
    hosting->group_steps = CUSTOM_GROUP_STEPS;
}

static void t_a_ninth_fake_driver_starts_and_takes_a_request(ctest_t *test) {
    static evhost_config hosting;
    static root_config root;
    static hostsim_config sim_config;
    static hostsim_request request;
    uint32_t client;
    core_str_t answer;
    request = (hostsim_request){.path = core_str_from_cstr("/mcp"),
                                .body = core_str_from_cstr("{\"ping\":1}")};
    init_custom_hosting(&hosting);
    root = (root_config){.host = &hosting, .program = "custom", .bindings = custom_bindings,
                         .binding_count = CUSTOM_BINDINGS, .drivers = custom_table,
                         .driver_count = build_drivers(CUSTOM_DRIVER_COUNT), .front = 0,
                         .issuer_kind = CUSTOM_ISSUER, .keys_selector = "desk.keys",
                         .endpoints_selector = "desk.table"};
    sim_config = (hostsim_config){.root = &root};
    CHECK(test, hostsim_init(&sim, &sim_config));
    CHECK_EQ_I64(test, hostsim_start(&sim), HOSTSIM_RUNNING);
    CHECK_EQ_U64(test, sim.memory.loop.config.driver_count, CUSTOM_DRIVER_COUNT);
    CHECK(test, sim.memory.loop.drivers[ROOT_SLOT_CLOCK].self == &sim.memory.clock);
    CHECK(test, sim.memory.loop.drivers[CUSTOM_DRIVER_SLOT].self == &fake_state);
    CHECK(test, sim.memory.loop.drivers[CUSTOM_SOCKET_SLOT].self == &sim.memory.sockets);
    CHECK_EQ_U64(test, fake_state.starts, 1);
    client = hostsim_post(&sim, hostsim_now(&sim), &request);
    CHECK_EQ_I64(test, hostsim_settle_calm(&sim), HOSTSIM_RUNNING);
    answer = hostsim_answer_of(&sim, client);
    CHECK(test, core_str_find(answer, core_str_from_cstr("200")) != CORE_NPOS);
    CHECK_EQ_U64(test, fake_state.taken, 1);
    CHECK(test, fake_state.turns > 0);
}

static void t_sixteen_drivers_accepted_and_limit_pinned(ctest_t *test) {
    static evhost_config hosting;
    static root_config root;
    static hostsim_config sim_config;
    CHECK_EQ_U64(test, DRVLOOP_DRIVERS, 16);
    init_custom_hosting(&hosting);
    root = (root_config){.host = &hosting, .program = "custom", .bindings = custom_bindings,
                         .binding_count = CUSTOM_BINDINGS, .drivers = custom_table,
                         .driver_count = build_drivers(DRVLOOP_DRIVERS), .front = 0,
                         .issuer_kind = CUSTOM_ISSUER, .keys_selector = "desk.keys",
                         .endpoints_selector = "desk.table"};
    sim_config = (hostsim_config){.root = &root};
    CHECK(test, hostsim_init(&sim, &sim_config));
    CHECK_EQ_I64(test, hostsim_start(&sim), HOSTSIM_RUNNING);
    CHECK_EQ_U64(test, sim.memory.loop.config.driver_count, 16);
    CHECK(test, sim.memory.loop.drivers[15].self == &sim.memory.sockets);
}

static void t_seventeen_drivers_refused_by_count(ctest_t *test) {
    uint8_t count = build_drivers(DRVLOOP_DRIVERS + 1u);
    CHECK_EQ_I64(test, run_table(custom_table, count), ROOT_EXIT_FAILED);
    CHECK(test, fx_said_error("root: the root configuration is invalid"));
}

static void t_hostsim_refuses_seventeen_before_write(ctest_t *test) {
    static evhost_config hosting;
    static root_config root;
    static hostsim_config sim_config;
    init_custom_hosting(&hosting);
    root = (root_config){.host = &hosting, .program = "custom", .bindings = custom_bindings,
                         .binding_count = CUSTOM_BINDINGS, .drivers = custom_table,
                         .driver_count = build_drivers(DRVLOOP_DRIVERS + 1u), .front = 0,
                         .issuer_kind = CUSTOM_ISSUER, .keys_selector = "desk.keys",
                         .endpoints_selector = "desk.table"};
    sim_config = (hostsim_config){.root = &root};
    CHECK(test, hostsim_init(&sim, &sim_config));
    CHECK_EQ_I64(test, hostsim_start(&sim), ROOT_EXIT_FAILED);
    CHECK_EQ_U64(test, sim.memory.driver_count, 0);
    CHECK(test, sim.memory.drivers == NULL);
}

static void t_loop_init_refuses_count_past_limit(ctest_t *test) {
    root_crew crew = {.world = &fx_world, .memory = &fx_memory, .program = "demo"};
    root_fx_reset();
    fx_memory.drivers = custom_table;
    fx_memory.driver_count = build_drivers(DRVLOOP_DRIVERS + 1u);
    CHECK(test, !root_loop_init(&crew));
}

static void t_refuses_clock_outside_slot_zero(ctest_t *test) {
    uint8_t count = build_base_table();
    for (uint8_t index = 0; index < count; index++) {
        if (custom_table[index].driver_id == ROOT_DRIVER_CLOCK) custom_table[index].slot = 1;
        else if (custom_table[index].slot == 1) custom_table[index].slot = 0;
    }
    CHECK_EQ_I64(test, run_table(custom_table, count), ROOT_EXIT_FAILED);
    CHECK(test, fx_said_error("root: the root configuration is invalid"));
}

static void t_refuses_socket_outside_last_slot(ctest_t *test) {
    uint8_t count = build_base_table();
    for (uint8_t index = 0; index < count; index++) {
        if (custom_table[index].driver_id == ROOT_DRIVER_SOCKET) custom_table[index].slot = ROOT_SLOT_EXPORTS;
        else if (custom_table[index].slot == ROOT_SLOT_EXPORTS) custom_table[index].slot = ROOT_SLOT_SOCKET;
    }
    CHECK_EQ_I64(test, run_table(custom_table, count), ROOT_EXIT_FAILED);
    CHECK(test, fx_said_error("root: the root configuration is invalid"));
}

static void t_refuses_missing_clock_row(ctest_t *test) {
    uint8_t count = build_base_table();
    for (uint8_t index = 0; index < count; index++) {
        if (custom_table[index].driver_id == ROOT_DRIVER_CLOCK) {
            custom_table[index].driver_id = CUSTOM_DRIVER_ID;
            custom_table[index].wire = fake_wire;
        }
    }
    CHECK_EQ_I64(test, run_table(custom_table, count), ROOT_EXIT_FAILED);
    CHECK(test, fx_said_error("root: the root configuration is invalid"));
}

static void t_refuses_missing_socket_row(ctest_t *test) {
    uint8_t count = build_base_table();
    for (uint8_t index = 0; index < count; index++) {
        if (custom_table[index].driver_id == ROOT_DRIVER_SOCKET) {
            custom_table[index].driver_id = CUSTOM_DRIVER_ID;
            custom_table[index].wire = fake_wire;
        }
    }
    CHECK_EQ_I64(test, run_table(custom_table, count), ROOT_EXIT_FAILED);
    CHECK(test, fx_said_error("root: the root configuration is invalid"));
}

static void t_refuses_duplicate_id(ctest_t *test) {
    uint8_t count = build_base_table();
    custom_table[0].driver_id = custom_table[1].driver_id;
    custom_table[0].wire = fake_wire;
    CHECK_EQ_I64(test, run_table(custom_table, count), ROOT_EXIT_FAILED);
    CHECK(test, fx_said_error("root: the root configuration is invalid"));
}

static void t_refuses_duplicate_slot(ctest_t *test) {
    uint8_t count = build_base_table();
    custom_table[0].slot = custom_table[1].slot;
    CHECK_EQ_I64(test, run_table(custom_table, count), ROOT_EXIT_FAILED);
    CHECK(test, fx_said_error("root: the root configuration is invalid"));
}

static void t_refuses_slot_out_of_range(ctest_t *test) {
    uint8_t count = build_base_table();
    custom_table[0].slot = count;
    CHECK_EQ_I64(test, run_table(custom_table, count), ROOT_EXIT_FAILED);
    CHECK(test, fx_said_error("root: the root configuration is invalid"));
}

static void t_refuses_id_zero(ctest_t *test) {
    uint8_t count = build_base_table();
    custom_table[0].driver_id = 0;
    custom_table[0].wire = fake_wire;
    CHECK_EQ_I64(test, run_table(custom_table, count), ROOT_EXIT_FAILED);
    CHECK(test, fx_said_error("root: the root configuration is invalid"));
}

static void t_refuses_null_port(ctest_t *test) {
    uint8_t count = build_base_table();
    custom_table[0].port = NULL;
    CHECK_EQ_I64(test, run_table(custom_table, count), ROOT_EXIT_FAILED);
    CHECK(test, fx_said_error("root: the root configuration is invalid"));
}

static void t_refuses_null_wire(ctest_t *test) {
    uint8_t count = build_base_table();
    custom_table[0].wire = NULL;
    CHECK_EQ_I64(test, run_table(custom_table, count), ROOT_EXIT_FAILED);
    CHECK(test, fx_said_error("root: the root configuration is invalid"));
}

static void t_refuses_null_drivers_with_count(ctest_t *test) {
    CHECK_EQ_I64(test, run_table(NULL, ROOT_SLOTS), ROOT_EXIT_FAILED);
    CHECK(test, fx_said_error("root: the root configuration is invalid"));
}

static void t_refuses_builtin_wire_under_other_id(ctest_t *test) {
    uint8_t count = build_drivers(CUSTOM_DRIVER_COUNT);
    custom_table[count - 1u].wire = root_wire_call;
    CHECK_EQ_I64(test, run_table(custom_table, count), ROOT_EXIT_FAILED);
    CHECK(test, fx_said_error("root: the root configuration is invalid"));
}

CTEST_SUITE("root_custom_driver",
            {"a_ninth_fake_driver_starts_and_takes_a_request", t_a_ninth_fake_driver_starts_and_takes_a_request},
            {"sixteen_drivers_accepted_and_limit_pinned", t_sixteen_drivers_accepted_and_limit_pinned},
            {"seventeen_drivers_refused_by_count", t_seventeen_drivers_refused_by_count},
            {"hostsim_refuses_seventeen_before_write", t_hostsim_refuses_seventeen_before_write},
            {"loop_init_refuses_count_past_limit", t_loop_init_refuses_count_past_limit},
            {"refuses_clock_outside_slot_zero", t_refuses_clock_outside_slot_zero},
            {"refuses_socket_outside_last_slot", t_refuses_socket_outside_last_slot},
            {"refuses_missing_clock_row", t_refuses_missing_clock_row},
            {"refuses_missing_socket_row", t_refuses_missing_socket_row},
            {"refuses_duplicate_id", t_refuses_duplicate_id},
            {"refuses_duplicate_slot", t_refuses_duplicate_slot},
            {"refuses_slot_out_of_range", t_refuses_slot_out_of_range},
            {"refuses_id_zero", t_refuses_id_zero},
            {"refuses_null_port", t_refuses_null_port},
            {"refuses_null_wire", t_refuses_null_wire},
            {"refuses_null_drivers_with_count", t_refuses_null_drivers_with_count},
            {"refuses_builtin_wire_under_other_id", t_refuses_builtin_wire_under_other_id})
