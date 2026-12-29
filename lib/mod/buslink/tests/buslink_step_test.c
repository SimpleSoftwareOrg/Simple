#include <stdbool.h>
#include <stdint.h>
#include <string.h>

#include "ctest/ctest.h"
#include "lib/mod/buslink/tests/buslinkbench.h"
#include "lib/sim/fleetsim/fleetsim.h"
#include "lib/sim/machinesim/machinesim.h"

enum { FILES = 4, DISK_BYTES = 8388608, SLACK_BYTES = 65536, MEMORY_BYTES = 4194304, BLOCK_BYTES = 512, GROUP_STEPS = 8,
       REFUSAL_LIMIT = 4, WALL_SECONDS = 1767225600, SEED = 5, KINDS = 32, REFS = 64, INSTANCES = 4, AT_ONCE = 2,
       FEWEST_STEPS = 20, MOST_STEPS = 200, SEEN = 32 };

typedef struct step_sent {
    buslinkbench_way way;
    uint16_t kind;
    uint64_t seq;
    uint64_t before;
} step_sent;

typedef struct step_seen {
    uint64_t numbers[SEEN];
    uint32_t count;
    uint32_t refused;
} step_seen;

static const step_sent story[] = {
    {{2, 1}, BUSLINKBENCH_THERE_COUNT, 101, 0},     {{3, 1}, BUSLINKBENCH_THERE_COUNT, 201, 0},
    {{2, 1}, BUSLINKBENCH_THERE_COUNT, 101, 0},     {{2, 1}, BUSLINKBENCH_THERE_COUNT, 104, 101},
    {{2, 1}, BUSLINKBENCH_THERE_NOTHING, 105, 104}, {{2, 1}, BUSLINKBENCH_THERE_COUNT, 108, 105},
    {{3, 1}, BUSLINKBENCH_THERE_COUNT, 202, 201},   {{2, 1}, BUSLINKBENCH_THERE_COUNT, 108, 105},
};
static const uint64_t wanted[] = {101, 201, 104, 108, 202};

static _Alignas(16) unsigned char storage[DISK_BYTES + SLACK_BYTES];
static _Alignas(8) unsigned char memory[MEMORY_BYTES];
static evplan_kind kinds[KINDS];
static evplan_ref refs[REFS];
static evplan_instance instances[INSTANCES];
static machinesim machine;
static simrng_t numbers;
static rawfile_guard guard;
static evhost host;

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

static bool deliver(const evhost_outlet *outlet, const evhost_delivery *delivery) {
    (void)outlet;
    (void)delivery;
    return true;
}

static bool new_machine(void) {
    const machinesim_setup setup = {.profile = &machinesim_profiles[0], .random = &numbers, .storage = storage,
                                    .storage_bytes = sizeof storage, .content_bytes = DISK_BYTES, .files = FILES,
                                    .wall_sec = WALL_SECONDS};
    simrng_seed(&numbers, SEED);
    buslinkbench_initial = buslinkbench_table;
    return machinesim_init(&machine, &setup);
}

static evhost_config host_config(void) {
    static const ports_lock_ops_t lock_ops = {.acquire = lock_acquire, .release = lock_release, .held = lock_held};
    evhost_config config = {
        .application = &buslinkbench_application, .files = simfs_port(&machine.disk), .file_name = core_str_from_cstr("events"),
        .lock = {.ops = &lock_ops}, .lock_key = core_str_from_cstr("events.lock"), .wall = simclock_wall_port(&machine.clock),
        .random = simrng_port(&numbers), .outlet = {.deliver = deliver}, .guard = &guard,
        .tables = {kinds, KINDS, refs, REFS, instances, INSTANCES}, .memory = {.bytes = memory, .size = sizeof memory},
        .group_bytes = BUSLINKBENCH_STEP_BYTES, .window_bytes = RAWFILE_MIN_WINDOW_BYTES, .block_bytes = BLOCK_BYTES,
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

static bool push(const step_sent *sent) {
    static _Alignas(8) unsigned char payload[EV_MAX_PAYLOAD_BYTES];
    const buslinkbench_count count = {.number = sent->seq};
    buslink_arrived event = buslinkbench_event(sent->way, sent->kind, sent->seq, sent->before);
    evhost_input input = {.kind = BUSLINKBENCH_ARRIVED, .payload = payload};
    event.bytes = sizeof count;
    input.len = buslinkbench_pack(payload, &event, &count);
    return evhost_push(&host, &input) == EVHOST_OK;
}

static bool send_all(void) {
    for (uint32_t index = 0; index < sizeof story / sizeof story[0]; index++) {
        if (!push(&story[index])) return false;
        if (index % AT_ONCE == AT_ONCE - 1 && !drain()) return false;
    }
    return drain();
}

static bool note_record(void *context, const rawfile_record *record) {
    step_seen *seen = context;
    buslinkbench_count count;
    if (record->type != RAWFILE_EVENT) return true;
    if (record->head.kind == BUSLINKBENCH_REFUSED) seen->refused++;
    if (record->head.kind != BUSLINKBENCH_COUNT || seen->count == SEEN) return true;
    memcpy(&count, record->payload, sizeof count);
    seen->numbers[seen->count++] = count.number;
    return true;
}

static void check_target(ctest_t *test) {
    step_seen seen = {.count = 0};
    CHECK_EQ_I64(test, evhost_scan(&host, note_record, &seen), EVHOST_OK);
    CHECK_EQ_U64(test, seen.count, sizeof wanted / sizeof wanted[0]);
    CHECK(test, memcmp(seen.numbers, wanted, sizeof wanted) == 0);
    CHECK_EQ_U64(test, seen.refused, 1);
    CHECK_EQ_U64(test, buslinkbench_last((buslinkbench_way){2, 1}), 108);
    CHECK_EQ_U64(test, buslinkbench_last((buslinkbench_way){3, 1}), 202);
}

static bool dies_at(ctest_t *test, uint64_t file_step) {
    bool died;
    CHECK(test, new_machine() && machinesim_crash_at(&machine, file_step));
    died = !(host_open() && send_all());
    CHECK(test, died == !machinesim_is_up(&machine));
    if (!died) return false;
    CHECK(test, machinesim_start(&machine) && host_open() && send_all());
    check_target(test);
    evhost_close(&host);
    return true;
}

static void t_the_event_and_its_number_are_one_step(ctest_t *test) {
    uint64_t file_step = 1;
    while (file_step < MOST_STEPS && dies_at(test, file_step)) file_step++;
    CHECK(test, file_step >= FEWEST_STEPS && file_step < MOST_STEPS);
}

static void t_a_new_start_goes_on_with_the_numbers(ctest_t *test) {
    CHECK(test, new_machine() && host_open() && send_all());
    evhost_close(&host);
    CHECK(test, host_open());
    check_target(test);
    CHECK(test, send_all());
    check_target(test);
    evhost_close(&host);
}

static void t_the_plan_is_sound_and_the_table_good(ctest_t *test) {
    static evplan plan;
    const evplan_args args = {.application = &buslinkbench_application, .mode = EVWIRE_STRICT,
                              .tables = {kinds, KINDS, refs, REFS, instances, INSTANCES}};
    evwire_report report;
    buslinkbench_initial = buslinkbench_table;
    CHECK_EQ_I64(test, evplan_build(&plan, &args, &report), EVPLAN_OK);
    CHECK_EQ_I64(test, report.finding, EVWIRE_OK);
    CHECK_EQ_I64(test, buslink_table_check(&buslinkbench_application).fault, BUSLINK_TABLE_GOOD);
}

CTEST_SUITE("buslink_step",
            {"the_event_and_its_number_are_one_step", t_the_event_and_its_number_are_one_step},
            {"a_new_start_goes_on_with_the_numbers", t_a_new_start_goes_on_with_the_numbers},
            {"the_plan_is_sound_and_the_table_good", t_the_plan_is_sound_and_the_table_good})
