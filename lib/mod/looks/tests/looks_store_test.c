#include <stdbool.h>
#include <stdint.h>
#include <string.h>

#include "ctest/ctest.h"
#include "lib/mod/looks/tests/looks_bench.h"
#include "lib/sim/fleetsim/fleetsim.h"
#include "lib/sim/machinesim/machinesim.h"

enum { FILES = 4, DISK_BYTES = 8388608, SLACK_BYTES = 65536, MEMORY_BYTES = 4194304, BLOCK_BYTES = 512, GROUP_STEPS = 8,
       REFUSAL_LIMIT = 4, WALL_SECONDS = 1798106400, SEED = 5, KINDS = 32, REFS = 64, INSTANCES = 4, INBOX_BYTES = 131072,
       INBOX_INPUTS = 4, GROUP_BYTES = 262144, FAULTS_MOST = 64, ANNA = LOOKS_BENCH_ANNA };

typedef struct looks_door {
    looks_wait wait;
    uint32_t heard;
    uint32_t shown;
} looks_door;

static const ev_kind_ref outlets[] = {{.kind = LOOKS_BENCH_NOTED, .entry = &looks_noted_entry}};
static const ev_system desk = {.name = "desk", .subsystems = &looks_bench_subsystem, .subsystem_count = 1,
                               .inputs = looks_bench_inputs, .input_count = LOOKS_BENCH_INPUTS, .outlets = outlets,
                               .outlet_count = 1, .step_bytes = GROUP_BYTES, .inbox_bytes = INBOX_BYTES,
                               .inbox_inputs = INBOX_INPUTS};
static const ev_system *const systems[] = {&desk};
static const ev_application application = {.name = "looksbench", .systems = systems, .system_count = 1};

static _Alignas(16) unsigned char storage[DISK_BYTES + SLACK_BYTES];
static _Alignas(8) unsigned char memory[MEMORY_BYTES];
static evplan_kind kinds[KINDS];
static evplan_ref refs[REFS];
static evplan_instance instances[INSTANCES];
static machinesim machine;
static simrng_t numbers;
static rawfile_guard guard;
static evhost host;
static looks_door door;

static ports_lock_err_t lock_acquire(void *context, core_str_t key, uint64_t deadline_ms) {
    (void)context;
    (void)key;
    (void)deadline_ms;
    return PORTS_LOCK_OK;
}

static ports_lock_err_t lock_release(void *context) {
    (void)context;
    return PORTS_LOCK_OK;
}

static bool lock_held(void *context) {
    (void)context;
    return true;
}

static bool door_hears(const evhost_outlet *outlet, const evhost_delivery *delivery) {
    looks_door *here = outlet->context;
    looks_noted noted;
    uint32_t place = 0;
    memcpy(&noted, delivery->payload, sizeof noted);
    here->heard++;
    if (delivery->again) return true;
    if (looks_may_open(&here->wait, 1, &noted, &place)) here->shown++;
    return true;
}

static evhost_config host_config(void) {
    static const ports_lock_ops_t lock_ops = {.acquire = lock_acquire, .release = lock_release, .held = lock_held};
    evhost_config config = {
        .application = &application, .files = simfs_port(&machine.disk), .file_name = core_str_from_cstr("events"),
        .lock = {.ops = &lock_ops}, .lock_key = core_str_from_cstr("events.lock"), .wall = simclock_wall_port(&machine.clock),
        .random = simrng_port(&numbers), .outlet = {.context = &door, .deliver = door_hears}, .guard = &guard,
        .tables = {kinds, KINDS, refs, REFS, instances, INSTANCES}, .memory = {.bytes = memory, .size = sizeof memory},
        .group_bytes = GROUP_BYTES, .window_bytes = RAWFILE_MIN_WINDOW_BYTES, .block_bytes = BLOCK_BYTES,
        .group_steps = GROUP_STEPS, .refusal_limit = REFUSAL_LIMIT, .check_states = true};
    config.reserve_bytes = evhost_drain_bytes(&config);
    return config;
}

static bool host_open(void) {
    static evhost_config config;
    memset(&host, 0, sizeof host);
    memset(&guard, 0, sizeof guard);
    config = host_config();
    return evhost_open(&host, &config, NULL) == EVHOST_OK;
}

static bool drain(void) {
    evhost_rc said = EVHOST_OK;
    while (said == EVHOST_OK) said = evhost_run(&host, NULL);
    return said == EVHOST_IDLE;
}

static bool push(uint16_t kind, const void *payload, uint32_t length) {
    evhost_input input = {.kind = kind, .payload = payload, .len = length};
    return evhost_push(&host, &input) == EVHOST_OK;
}

static bool door_asks(uint64_t event) {
    looks_asked asked = looks_bench_question(ANNA, event);
    looks_begin(&door.wait, &asked);
    if (!push(LOOKS_BENCH_ASKED, &asked, sizeof asked)) return false;
    return drain();
}

static bool begin(void) {
    const machinesim_setup setup = {.profile = &machinesim_profiles[0], .random = &numbers, .storage = storage,
                                    .storage_bytes = sizeof storage, .content_bytes = DISK_BYTES, .files = FILES,
                                    .wall_sec = WALL_SECONDS};
    _Alignas(8) unsigned char payload[LOOKS_BENCH_ADDED_BYTES];
    people_owner_accepted accepted = {.person = ANNA, .how = PEOPLE_BY_CODE};
    memset(&door, 0, sizeof door);
    looks_bench_pack_person(payload, ANNA);
    simrng_seed(&numbers, SEED);
    return machinesim_init(&machine, &setup) && host_open() && push(LOOKS_BENCH_ADDED, payload, sizeof payload) &&
           push(LOOKS_BENCH_ACCEPTED, &accepted, sizeof accepted) && drain();
}

static bool count_note(void *context, const rawfile_record *record) {
    uint32_t *found = context;
    if (record->type == RAWFILE_EVENT && record->head.kind == LOOKS_BENCH_NOTED) (*found)++;
    return true;
}

static uint32_t notes_after_a_start(void) {
    uint32_t found = 0;
    evhost_close(&host);
    if (!machinesim_is_up(&machine) && !machinesim_start(&machine)) return UINT32_MAX;
    if (!host_open() || evhost_scan(&host, count_note, &found) != EVHOST_OK) return UINT32_MAX;
    return found;
}

static void t_a_stored_note_opens_once_also_after_a_start(ctest_t *test) {
    CHECK(test, begin() && door_asks(5));
    CHECK(test, door.heard == 1u && door.shown == 1u);
    CHECK_EQ_U64(test, notes_after_a_start(), 1);
    CHECK(test, door.heard == 2u && door.shown == 1u);
    CHECK(test, door_asks(5));
    CHECK(test, door.heard == 3u && door.shown == 2u);
    CHECK_EQ_U64(test, notes_after_a_start(), 2);
    evhost_close(&host);
}

static void t_a_note_heard_again_opens_no_question_that_still_waits(ctest_t *test) {
    const simfs_fault_t fault = {.kind = SIMFS_FAULT_FSYNC_IO, .arg = 1};
    CHECK(test, begin() && door_asks(5) && simfs_fault(&machine.disk, &fault));
    CHECK(test, !door_asks(5));
    CHECK(test, door.heard == 1u && door.shown == 1u);
    CHECK_EQ_U64(test, notes_after_a_start(), 1);
    CHECK(test, door.heard == 2u && door.wait.waits == 1u);
    CHECK_EQ_U64(test, door.shown, 1);
    evhost_close(&host);
}

static bool store_fails_at(ctest_t *test, uint64_t sync) {
    const simfs_fault_t fault = {.kind = SIMFS_FAULT_FSYNC_IO, .arg = sync};
    CHECK(test, begin() && simfs_fault(&machine.disk, &fault));
    if (door_asks(5)) return false;
    CHECK_EQ_U64(test, door.heard, 0);
    CHECK_EQ_U64(test, door.shown, 0);
    CHECK_EQ_U64(test, notes_after_a_start(), 0);
    CHECK_EQ_U64(test, door.shown, 0);
    evhost_close(&host);
    return true;
}

static void t_content_without_a_stored_note_is_not_possible(ctest_t *test) {
    uint64_t sync = 1;
    while (sync < FAULTS_MOST && store_fails_at(test, sync)) sync++;
    CHECK(test, sync > 1u && sync < FAULTS_MOST);
    CHECK_EQ_U64(test, door.shown, 1);
    evhost_close(&host);
}

static bool dies_at(ctest_t *test, uint64_t file_step) {
    uint32_t shown = 0;
    CHECK(test, begin() && machinesim_crash_at(&machine, file_step));
    if (door_asks(5) && door_asks(6)) return false;
    shown = door.shown;
    CHECK(test, notes_after_a_start() >= shown);
    CHECK_EQ_U64(test, door.shown, shown);
    evhost_close(&host);
    return true;
}

static void t_a_machine_that_dies_has_a_note_for_all_that_was_shown(ctest_t *test) {
    uint64_t file_step = 1;
    while (file_step < FAULTS_MOST && dies_at(test, file_step)) file_step++;
    CHECK(test, file_step > 2u && file_step < FAULTS_MOST);
    CHECK_EQ_U64(test, door.shown, 2);
    evhost_close(&host);
}

CTEST_SUITE("looks_store", {"content_without_a_stored_note_is_not_possible", t_content_without_a_stored_note_is_not_possible},
            {"a_stored_note_opens_once_also_after_a_start", t_a_stored_note_opens_once_also_after_a_start},
            {"a_note_heard_again_opens_no_question_that_still_waits",
             t_a_note_heard_again_opens_no_question_that_still_waits},
            {"a_machine_that_dies_has_a_note_for_all_that_was_shown",
             t_a_machine_that_dies_has_a_note_for_all_that_was_shown})
