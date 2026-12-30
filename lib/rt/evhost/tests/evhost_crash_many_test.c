#include <stdbool.h>
#include <stdint.h>
#include <string.h>

#include "ctest/ctest.h"
#include "lib/rt/evhost/tests/kit.h"
#include "lib/rt/evhost/tests/many.h"
#include "lib/rt/evreplay/evreplay.h"

enum { MANY_KINDS = 512, MANY_REFS = 1024, MANY_INSTANCES = 8, MANY_MEMORY = 1024 * 1024, MANY_SCRATCH = 64 };

typedef struct many_room {
    evplan_kind kinds[MANY_KINDS];
    evplan_ref refs[MANY_REFS];
    evplan_instance instances[MANY_INSTANCES];
} many_room;

static many_room host_room;
static many_room replay_room;
static evhost_config config;
static uint16_t least_rows;

static const uint16_t BEFORE_NOTES[] = {0, 39, 40, 41, 98, 99, 99, 40};
static const uint16_t LATER_NOTES[] = {99, 0, 40, 57, 99, 39};

static evplan_tables tables_of(many_room *room) {
    return (evplan_tables){room->kinds, MANY_KINDS, room->refs, MANY_REFS, room->instances, MANY_INSTANCES};
}

static evhost_rc open_on(const ev_application *application) {
    config = evhost_kit_config(application);
    config.tables = tables_of(&host_room);
    return evhost_kit_open(&config, NULL);
}

static void push_notes(const uint16_t *notes, uint32_t count) {
    for (uint32_t index = 0; index < count; index++) {
        many_note note = {.value = index};
        evhost_input input = kit_input(MANY_GATE, (uint16_t)(MANY_GATE_NOTE + notes[index]), &note, sizeof note);
        (void)evhost_push(&kit_host, &input);
    }
}

static void before_process(void) {
    (void)open_on(many_routes_before_application());
    push_notes(BEFORE_NOTES, sizeof BEFORE_NOTES / sizeof BEFORE_NOTES[0]);
    (void)kit_drain(NULL);
    evhost_close(&kit_host);
}

static void later_process(void) {
    kit_process_died();
    many_routes_reset();
    (void)open_on(many_routes_application());
    push_notes(LATER_NOTES, sizeof LATER_NOTES / sizeof LATER_NOTES[0]);
    (void)kit_drain(NULL);
    evhost_close(&kit_host);
}

static void no_session(void) {
    evhost_kit_reset();
    many_routes_reset();
    least_rows = MANY_ROUTES;
}

static void first_session(void) {
    no_session();
    (void)open_on(many_routes_before_application());
    push_notes(BEFORE_NOTES, 1);
    (void)kit_drain(NULL);
    evhost_close(&kit_host);
    least_rows = 360;
}

static uint64_t scenario_steps(void (*session)(void)) {
    uint64_t first;
    session();
    first = simfs_steps(&kit_fs);
    before_process();
    later_process();
    return simfs_steps(&kit_fs) - first;
}

static evreplay_rc replay_now(void) {
    static evreplay replay;
    static rawfile_guard guard;
    static _Alignas(8) unsigned char memory[MANY_MEMORY];
    static _Alignas(8) unsigned char scratch[MANY_SCRATCH];
    static const char name[] = "events";
    evreplay_report replayed;
    evreplay_config settings = {.application = many_routes_application(), .file_name = {.ptr = name, .len = sizeof name - 1u},
                                .guard = &guard, .tables = tables_of(&replay_room), .memory = memory,
                                .memory_bytes = sizeof memory, .scratch = scratch, .scratch_bytes = sizeof scratch,
                                .group_bytes = KIT_GROUP_BYTES, .window_bytes = KIT_WINDOW_BYTES};
    settings.files = simfs_port(&kit_fs);
    guard.poisoned = false;
    return evreplay_run(&replay, &settings, &replayed);
}

static uint32_t taken_of(uint32_t count, const kit_record *origin, uint16_t system) {
    uint32_t taken = 0;
    for (uint32_t index = 0; index < count; index++) {
        const kit_record *record = &kit_records[index];
        if (record->type != RAWFILE_RECEIVED || record->system != system) continue;
        taken += record->origin.offset == origin->offset;
    }
    return taken;
}

static bool is_note(const kit_record *record) {
    return record->type == RAWFILE_EVENT && record->system == MANY_GATE && record->kind >= MANY_GATE_NOTE;
}

static bool every_note_taken_once(uint32_t count, many_tally *expected) {
    memset(expected, 0, sizeof *expected);
    for (uint32_t index = 0; index < count; index++) {
        const kit_record *record = &kit_records[index];
        if (!is_note(record)) continue;
        expected->taken[(record->kind - MANY_GATE_NOTE) % MANY_NOTES]++;
        for (uint16_t system = MANY_LEFT; system <= MANY_RIGHT; system++) {
            if (taken_of(count, record, system) != 1) return false;
        }
    }
    return true;
}

static void expect_every_hall_whole(ctest_t *test) {
    many_tally expected;
    uint32_t count = kit_walk();
    CHECK(test, count != UINT32_MAX);
    CHECK(test, every_note_taken_once(count, &expected));
    for (uint16_t system = MANY_LEFT; system <= MANY_RIGHT; system++) {
        CHECK_EQ_MEM(test, many_routes_tally(system), sizeof expected, &expected, sizeof expected);
    }
}

static void last_process(ctest_t *test) {
    kit_process_died();
    many_routes_reset();
    CHECK_EQ_I64(test, open_on(many_routes_application()), EVHOST_OK);
    CHECK(test, kit_host.links.route_count == 360 || kit_host.links.route_count == least_rows);
    CHECK_EQ_I64(test, kit_drain(NULL), EVHOST_IDLE);
    expect_every_hall_whole(test);
    evhost_close(&kit_host);
    CHECK_EQ_I64(test, replay_now(), EVREPLAY_SAME);
    expect_every_hall_whole(test);
}

static void sweep(ctest_t *test, simfs_fault_kind_t kind, void (*session)(void)) {
    uint64_t steps = scenario_steps(session);
    CHECK(test, steps > 20);
    for (uint64_t step = 1; step <= steps; step++) {
        session();
        CHECK(test, simfs_fault(&kit_fs, &(simfs_fault_t){kind, step}));
        before_process();
        later_process();
        if (kind == SIMFS_FAULT_DIE) CHECK(test, simfs_revive(&kit_fs));
        last_process(test);
    }
}

static void t_360_route_rows_cut_at_each_write_deliver_every_note_once(ctest_t *test) {
    sweep(test, SIMFS_FAULT_DIE, first_session);
}

static void t_a_fresh_file_cut_at_each_write_delivers_every_note_once(ctest_t *test) {
    sweep(test, SIMFS_FAULT_DIE, no_session);
}

static void t_360_route_rows_crashed_at_each_write_deliver_every_note_once(ctest_t *test) {
    sweep(test, SIMFS_FAULT_CRASH, first_session);
}

static void t_a_fresh_file_crashed_at_each_write_delivers_every_note_once(ctest_t *test) {
    sweep(test, SIMFS_FAULT_CRASH, no_session);
}

static void t_a_hall_that_took_nothing_takes_every_earlier_note(ctest_t *test) {
    static const uint16_t unrouted[] = {40, 98, 99, 99};
    no_session();
    CHECK_EQ_I64(test, open_on(many_routes_before_application()), EVHOST_OK);
    push_notes(unrouted, sizeof unrouted / sizeof unrouted[0]);
    CHECK_EQ_I64(test, kit_drain(NULL), EVHOST_IDLE);
    evhost_close(&kit_host);
    CHECK_EQ_U64(test, many_routes_tally(MANY_LEFT)->taken[99], 2);
    CHECK_EQ_U64(test, many_routes_tally(MANY_RIGHT)->taken[99], 0);
    least_rows = 360;
    last_process(test);
    CHECK_EQ_U64(test, many_routes_tally(MANY_RIGHT)->taken[99], 2);
    last_process(test);
}

static void t_a_build_of_240_routes_grows_to_360_rows_and_replays_same(ctest_t *test) {
    first_session();
    CHECK_EQ_I64(test, open_on(many_routes_before_application()), EVHOST_OK);
    CHECK_EQ_U64(test, kit_host.links.route_count, 240);
    evhost_close(&kit_host);
    before_process();
    later_process();
    CHECK_EQ_U64(test, many_routes_tally(MANY_RIGHT)->taken[99], 4);
    CHECK_EQ_U64(test, many_routes_tally(MANY_RIGHT)->taken[40], 3);
    CHECK_EQ_U64(test, many_routes_tally(MANY_RIGHT)->taken[57], 1);
    CHECK_EQ_I64(test, replay_now(), EVREPLAY_SAME);
    last_process(test);
    CHECK_EQ_U64(test, MANY_ROUTES, 300);
}

CTEST_SUITE("evhost_crash_many",
            {"a_build_of_240_routes_grows_to_360_rows_and_replays_same",
             t_a_build_of_240_routes_grows_to_360_rows_and_replays_same},
            {"360_route_rows_cut_at_each_write_deliver_every_note_once",
             t_360_route_rows_cut_at_each_write_deliver_every_note_once},
            {"360_route_rows_crashed_at_each_write_deliver_every_note_once",
             t_360_route_rows_crashed_at_each_write_deliver_every_note_once},
            {"a_fresh_file_cut_at_each_write_delivers_every_note_once",
             t_a_fresh_file_cut_at_each_write_delivers_every_note_once},
            {"a_fresh_file_crashed_at_each_write_delivers_every_note_once",
             t_a_fresh_file_crashed_at_each_write_delivers_every_note_once},
            {"a_hall_that_took_nothing_takes_every_earlier_note", t_a_hall_that_took_nothing_takes_every_earlier_note})
