#include <stddef.h>
#include <string.h>

#include "ctest/ctest.h"
#include "lib/rt/evgraft/tests/evgraft_demo_app.h"
#include "lib/rt/evgraft/tests/evgraft_demo_twin.h"
#include "lib/rt/evhost/seat/evseat.h"

enum {
    SEAT_KIOSK = 0,
    SEAT_TALLY,
    SEAT_SYSTEMS,
    SEAT_ROUTES = 3,
    SEAT_TABLE_BYTES = 32768,
    SEAT_STATE_BYTES = 256,
    SEAT_MEMORY_BYTES = 1048576,
    SEAT_KINDS = 64,
    SEAT_INSTANCES = 8,
    SEAT_SCRATCH_BYTES = 64,
    SEAT_GROUP_BYTES = 262144,
    SEAT_BLOCK_BYTES = 4096,
    SEAT_WINDOW_BYTES = 73728,
    SEAT_RESERVE_BYTES = 65536,
    SEAT_FEW = 16
};

static _Alignas(8) unsigned char tables[SEAT_TABLE_BYTES];
static _Alignas(8) unsigned char states[SEAT_STATE_BYTES];
static _Alignas(8) unsigned char memory[SEAT_MEMORY_BYTES];
static _Alignas(16) unsigned char scratch[SEAT_SCRATCH_BYTES];
static _Alignas(8) evplan_kind kinds[SEAT_KINDS];
static _Alignas(8) evplan_ref refs[SEAT_KINDS];
static _Alignas(8) evplan_instance instances[SEAT_INSTANCES];

static evgraft_twin_data twin;
static ev_instance tally_instances[2];
static ev_subsystem tally_subsystem;
static ev_system tally;
static ev_route routes[SEAT_ROUTES];
static const ev_system *foreign_systems[SEAT_SYSTEMS];
static ev_application application;
static evhost_config foreign;
static evseat_room room;
static evseat seat;
static evseat_report report;

static const ev_entry *const known_entries[] = {&evgraft_app_add_entry, &evgraft_app_answer_entry};
static const ev_catalog known_catalog = {.name = "seat.known", .scope = EV_SCOPE_FOREIGN, .entries = known_entries,
                                         .entry_count = sizeof known_entries / sizeof known_entries[0]};
static const ev_system known = {.name = "seat.known", .foreign = &known_catalog};

static void take_file(void) {
    evgraft_twin_copy(&twin);
    tally = evgraft_app_tally;
    tally_subsystem = evgraft_app_tally.subsystems[0];
    memcpy(tally_instances, tally_subsystem.instances, sizeof tally_instances);
    tally_instances[0].state = NULL;
    tally_instances[1].state = NULL;
    tally_subsystem.instances = tally_instances;
    tally.subsystems = &tally_subsystem;
    foreign_systems[SEAT_KIOSK] = &twin.kiosk;
    foreign_systems[SEAT_TALLY] = &tally;
    memcpy(routes, evgraft_app_routes, sizeof routes);
    routes[0].entry = &twin.add_entry;
    application = (ev_application){.name = "demo", .systems = foreign_systems, .system_count = SEAT_SYSTEMS, .routes = routes,
                                   .route_count = SEAT_ROUTES};
    foreign = (evhost_config){.application = &application, .group_bytes = SEAT_GROUP_BYTES, .window_bytes = SEAT_WINDOW_BYTES,
                              .block_bytes = SEAT_BLOCK_BYTES, .group_steps = 4, .scratch_bytes = SEAT_SCRATCH_BYTES,
                              .refusal_limit = 1, .reserve_bytes = SEAT_RESERVE_BYTES};
}

static void take_room(void) {
    memset(tables, 0, sizeof tables);
    memset(states, 0, sizeof states);
    room = (evseat_room){.states = states, .state_bytes = sizeof states, .tables = tables, .table_bytes = sizeof tables,
                         .plan = {.kinds = kinds, .kind_cap = SEAT_KINDS, .refs = refs, .ref_cap = SEAT_KINDS,
                                  .instances = instances, .instance_cap = SEAT_INSTANCES},
                         .memory = {.bytes = memory, .size = sizeof memory}, .scratch = scratch,
                         .scratch_bytes = sizeof scratch, .states_are_zero = true};
}

static evseat_rc seated(void) {
    const evseat_args args = {.foreign = &foreign, .known = &known, .room = &room};
    evseat_rc result = evseat_begin(&seat, &args, &report);
    for (uint32_t turn = 0; result == EVSEAT_OK && !seat.done && turn < SEAT_FEW; turn++) result = evseat_turn(&seat, &report);
    return result;
}

static evseat_rc fresh_seated(void) {
    take_file();
    take_room();
    return seated();
}

static bool holds(const void *bytes, size_t size, const void *address) {
    uintptr_t first = (uintptr_t)bytes;
    uintptr_t place = (uintptr_t)address;
    return place >= first && place < first + size;
}

static void t_an_application_gets_a_seat_in_the_memory_of_the_program(ctest_t *test) {
    CHECK_EQ_I64(test, fresh_seated(), EVSEAT_OK);
    CHECK(test, seat.done);
    CHECK(test, seat.hosting.application == &seat.application);
    CHECK(test, seat.hosting.memory.bytes == memory && seat.hosting.scratch == scratch);
    for (uint16_t index = 0; index < SEAT_SYSTEMS; index++) {
        const ev_instance *first = seat.application.systems[index]->subsystems[0].instances;
        CHECK(test, holds(states, sizeof states, first->state));
        CHECK(test, holds(tables, sizeof tables, first));
    }
}

static void t_routes_and_tables_name_the_entries_of_the_program(ctest_t *test) {
    const ev_application *seats = &seat.application;
    CHECK_EQ_I64(test, fresh_seated(), EVSEAT_OK);
    CHECK_EQ_U64(test, seats->route_count, SEAT_ROUTES);
    CHECK(test, holds(tables, sizeof tables, seats->routes));
    CHECK(test, seats->routes[0].entry == &evgraft_app_add_entry);
    CHECK(test, seats->systems[SEAT_KIOSK]->outlets[0].entry == &evgraft_app_answer_entry);
    CHECK(test, seats->routes[1].entry == seats->systems[SEAT_KIOSK]->foreign->entries[1]);
}

static bool never(const evhost_outlet *outlet, const evhost_delivery *delivery) {
    (void)outlet;
    (void)delivery;
    return false;
}

typedef struct room_part {
    evseat_rc wanted;
    evseat_room smaller;
} room_part;

static evseat_room smaller_of(const evseat_room *most) {
    evseat_room taken = room;
    if (most->state_bytes != 0) taken.state_bytes = most->state_bytes;
    if (most->table_bytes != 0) taken.table_bytes = most->table_bytes;
    if (most->plan.kind_cap != 0) taken.plan.kind_cap = most->plan.kind_cap;
    if (most->plan.ref_cap != 0) taken.plan.ref_cap = most->plan.ref_cap;
    if (most->plan.instance_cap != 0) taken.plan.instance_cap = most->plan.instance_cap;
    if (most->memory.size != 0) taken.memory.size = most->memory.size;
    if (most->scratch_bytes != 0) taken.scratch_bytes = most->scratch_bytes;
    return taken;
}

static void t_each_part_of_the_room_that_is_too_small_is_named_with_both_sizes(ctest_t *test) {
    static const room_part parts[] = {
        {EVSEAT_STATES, {.state_bytes = SEAT_FEW}},
        {EVSEAT_TABLES, {.table_bytes = sizeof(ev_route) * SEAT_ROUTES + SEAT_FEW}},
        {EVSEAT_PLAN, {.plan = {.kind_cap = 1}}},
        {EVSEAT_PLAN, {.plan = {.ref_cap = 1}}},
        {EVSEAT_PLAN, {.plan = {.instance_cap = 1}}},
        {EVSEAT_HOST, {.memory = {.size = SEAT_FEW}}},
        {EVSEAT_SCRATCH, {.scratch_bytes = SEAT_FEW}},
    };
    CHECK_EQ_I64(test, fresh_seated(), EVSEAT_OK);
    const size_t whole_states = seat.states_used;
    const size_t whole_tables = seat.tables_used;
    for (size_t part = 0; part < sizeof parts / sizeof parts[0]; part++) {
        take_file();
        take_room();
        room = smaller_of(&parts[part].smaller);
        CHECK_EQ_I64(test, seated(), parts[part].wanted);
        CHECK(test, report.needed > report.room && report.room > 0);
        if (parts[part].wanted == EVSEAT_STATES) CHECK_EQ_U64(test, report.needed, whole_states);
        if (parts[part].wanted == EVSEAT_TABLES) CHECK_EQ_U64(test, report.needed, whole_tables);
        CHECK(test, !seat.done);
    }
}

static void t_head_rows_and_route_rows_count_too(ctest_t *test) {
    take_file();
    take_room();
    foreign.head_cap = SEAT_FEW;
    CHECK_EQ_I64(test, seated(), EVSEAT_HEADS);
    CHECK_EQ_U64(test, report.needed, SEAT_FEW);
    foreign.head_cap = 0;
    CHECK_EQ_I64(test, fresh_seated(), EVSEAT_OK);
    const size_t whole_tables = seat.tables_used;
    room.table_bytes = sizeof(ev_route);
    CHECK_EQ_I64(test, seated(), EVSEAT_TABLES);
    CHECK_EQ_U64(test, report.needed, whole_tables);
}

static void t_a_retired_route_gets_a_seat_too(ctest_t *test) {
    static ev_route retired;
    take_file();
    take_room();
    retired = routes[0];
    application.retired = &retired;
    application.retired_count = 1;
    application.route_count = SEAT_ROUTES - 1;
    application.routes = routes + 1;
    CHECK_EQ_I64(test, seated(), EVSEAT_OK);
    CHECK_EQ_U64(test, seat.application.retired_count, 1);
    CHECK(test, holds(tables, sizeof tables, seat.application.retired));
    CHECK(test, seat.application.retired[0].entry == &evgraft_app_add_entry);
    CHECK_EQ_U64(test, seat.application.retired[0].from_kind, retired.from_kind);
}

static void t_nothing_that_belongs_to_the_program_is_taken_from_a_file(ctest_t *test) {
    static const ports_kfs_ops_t files;
    static const ports_lock_ops_t lock;
    static const ports_wall_ops_t wall;
    static const ports_random_ops_t bytes;
    static const evhost_code code;
    static rawfile_guard guard;
    static evhost_beside beside;
    static evlink_head head;
    const evhost_config brought[] = {
        {.memory = {.bytes = memory}}, {.scratch = scratch}, {.head_rows = &head}, {.tables = {.kinds = kinds}}, {.tables = {.refs = refs}},
        {.tables = {.instances = instances}}, {.files = {.ops = &files}}, {.lock = {.ops = &lock}}, {.wall = {.ops = &wall}},
        {.random = {.ops = &bytes}}, {.outlet = {.deliver = never}}, {.guard = &guard}, {.resume = &beside}, {.codes = &code}};
    for (size_t index = 0; index < sizeof brought / sizeof brought[0]; index++) {
        take_file();
        take_room();
        foreign = brought[index];
        foreign.application = &application;
        CHECK_EQ_I64(test, seated(), EVSEAT_MEMORY_GIVEN);
    }
}

static void t_more_systems_or_routes_than_there_can_be_are_refused(ctest_t *test) {
    static const ev_system *many[EV_MAX_SYSTEMS + 1];
    static ev_route rows[EV_MAX_ROUTES + 1];
    take_file();
    take_room();
    for (size_t index = 0; index < sizeof many / sizeof many[0]; index++) many[index] = &tally;
    for (size_t index = 0; index < sizeof rows / sizeof rows[0]; index++) rows[index] = routes[0];
    application.systems = many;
    application.system_count = EV_MAX_SYSTEMS + 1;
    CHECK_EQ_I64(test, seated(), EVSEAT_NOT_WHOLE);
    take_file();
    application.routes = rows;
    application.route_count = EV_MAX_ROUTES + 1;
    room.table_bytes = sizeof(ev_route);
    CHECK_EQ_I64(test, seated(), EVSEAT_NOT_WHOLE);
    take_file();
    application.retired = rows;
    application.retired_count = EV_MAX_ROUTES + 1;
    CHECK_EQ_I64(test, seated(), EVSEAT_NOT_WHOLE);
}

static void t_a_file_that_brings_memory_or_ports_is_refused(ctest_t *test) {
    static rawfile_guard guard;
    take_file();
    take_room();
    foreign.memory.bytes = memory;
    CHECK_EQ_I64(test, seated(), EVSEAT_MEMORY_GIVEN);
    foreign.memory.bytes = NULL;
    foreign.guard = &guard;
    CHECK_EQ_I64(test, seated(), EVSEAT_MEMORY_GIVEN);
    foreign.guard = NULL;
    tally_instances[0].state = states;
    CHECK_EQ_I64(test, seated(), EVSEAT_GRAFT);
    CHECK_EQ_U64(test, report.system, SEAT_TALLY);
}

static void t_an_application_that_is_not_whole_is_refused(ctest_t *test) {
    take_file();
    take_room();
    foreign.application = NULL;
    CHECK_EQ_I64(test, seated(), EVSEAT_NOT_WHOLE);
    foreign.application = &application;
    foreign_systems[SEAT_TALLY] = NULL;
    CHECK_EQ_I64(test, seated(), EVSEAT_NOT_WHOLE);
    take_file();
    application.routes = NULL;
    CHECK_EQ_I64(test, seated(), EVSEAT_NOT_WHOLE);
    take_file();
    routes[0].entry = &evgraft_app_extra_entry;
    CHECK_EQ_I64(test, seated(), EVSEAT_ROUTE);
}

static void t_wrong_calls_are_refused(ctest_t *test) {
    evseat_args args = {.foreign = &foreign, .known = &known, .room = &room};
    take_file();
    take_room();
    CHECK_EQ_I64(test, evseat_begin(&seat, &args, NULL), EVSEAT_ARG);
    args.known = NULL;
    CHECK_EQ_I64(test, evseat_begin(&seat, &args, &report), EVSEAT_ARG);
    room.states = states + 1;
    CHECK_EQ_I64(test, seated(), EVSEAT_ARG);
    CHECK_EQ_I64(test, fresh_seated(), EVSEAT_OK);
    CHECK_EQ_I64(test, evseat_turn(&seat, &report), EVSEAT_ARG);
    CHECK_EQ_STR(test, evseat_result_name(EVSEAT_STATES), "states");
}

CTEST_SUITE("evseat",
            {"an_application_gets_a_seat_in_the_memory_of_the_program", t_an_application_gets_a_seat_in_the_memory_of_the_program},
            {"routes_and_tables_name_the_entries_of_the_program", t_routes_and_tables_name_the_entries_of_the_program},
            {"each_part_of_the_room_that_is_too_small_is_named_with_both_sizes",
             t_each_part_of_the_room_that_is_too_small_is_named_with_both_sizes},
            {"head_rows_and_route_rows_count_too", t_head_rows_and_route_rows_count_too},
            {"a_retired_route_gets_a_seat_too", t_a_retired_route_gets_a_seat_too},
            {"nothing_that_belongs_to_the_program_is_taken_from_a_file", t_nothing_that_belongs_to_the_program_is_taken_from_a_file},
            {"more_systems_or_routes_than_there_can_be_are_refused", t_more_systems_or_routes_than_there_can_be_are_refused},
            {"a_file_that_brings_memory_or_ports_is_refused", t_a_file_that_brings_memory_or_ports_is_refused},
            {"an_application_that_is_not_whole_is_refused", t_an_application_that_is_not_whole_is_refused},
            {"wrong_calls_are_refused", t_wrong_calls_are_refused})
