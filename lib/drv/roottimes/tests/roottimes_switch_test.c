#include <string.h>

#include "ctest/ctest.h"
#include "lib/drv/roottimes/src/roottimes_internal.h"
#include "lib/sim/simfs/simfs.h"

enum { FILES = 4, FILE_BYTES = 8192, STORAGE_BYTES = 131072, LOG_BYTES = 5000, WAITED_MS = 9, FIRST_BYTE = 0xAB, SECOND_BYTE = 0xCD };

static root_memory memory;
static posix_clock_t clock;
static posix_fs_t folder;
static root_world world;
static simfs_t files;
static _Alignas(16) unsigned char storage[STORAGE_BYTES];
static const char PROGRAM[] = "0123456789ab";
static const evhost_code NEW_CODE = {.digest = {FIRST_BYTE}};
static const evhost_code OLD_CODE = {.digest = {SECOND_BYTE}};
static const evhost_config BEFORE = {.codes = &OLD_CODE, .code_count = 1};
static const evhost_config LINKED = {.code_count = 0};

static int64_t read_clock(void *context, int clock_id, int64_t *sec, int64_t *nsec) {
    (void)context;
    (void)clock_id;
    *sec = 1;
    *nsec = 0;
    return 0;
}

static bool program_known;

static bool program_read(void *program, core_str_t *digits) {
    const bool *known = program;
    *digits = *known ? core_str_from_cstr(PROGRAM) : (core_str_t){NULL, 0};
    return *known;
}

static const posix_clock_sys_t CLOCK = {.gettime = read_clock};

static bool log_laid(void) {
    static const unsigned char bytes[LOG_BYTES] = {1};
    if (!simfs_init(&files, (simfs_storage){storage, sizeof storage}, FILES, FILE_BYTES)) return false;
    memory.data = simfs_port(&files);
    return memory.data.ops->replace(memory.data.ctx, core_str_from_cstr("events.raw"), (ports_bytes_t){bytes, sizeof bytes}, 0600) == PORTS_KFS_OK;
}

static bool switched(root_times_switch how, timelife *life) {
    const reqtime_config config = {.clock = &clock, .files = &folder};
    const root_crew crew = {.world = &world, .memory = &memory, .program = "demo"};
    if (!posix_clock_init(&clock, &CLOCK, NULL) || !reqtime_init(&memory.times.times, &config)) return false;
    world.times.program = &program_known;
    world.times.read_on = program_read;
    if (!log_laid()) return false;
    memory.hosting = (evhost_config){.codes = &NEW_CODE, .code_count = 1};
    memory.times.running = true;
    memory.times.serving = false;
    root_times_switched(&crew, &how);
    if (memory.times.times.store.held != 1) return false;
    memcpy(life, &memory.times.times.store.rows[0], sizeof *life);
    return memory.times.serving;
}

static void t_an_exchange_leaves_a_row_with_both_applications(ctest_t *test) {
    timelife life;
    program_known = true;
    CHECK(test, switched((root_times_switch){.before = &BEFORE, .waited_ms = WAITED_MS}, &life));
    CHECK(test, life.kind == TIMELIFE_SWITCH && life.ended == TIMEROW_WHOLE && life.log_bytes == LOG_BYTES);
    CHECK_EQ_U64(test, life.whole_us, 9000);
    CHECK_EQ_MEM(test, life.host, sizeof life.host, "0123456789ab", 12);
    CHECK_EQ_MEM(test, life.application, sizeof life.application, "ab0000000000", 12);
    CHECK_EQ_MEM(test, life.before, sizeof life.before, "cd0000000000", 12);
}

static void t_the_way_back_and_a_linked_application_are_told(ctest_t *test) {
    timelife life;
    program_known = true;
    CHECK(test, switched((root_times_switch){.before = &LINKED, .waited_ms = UINT32_MAX, .came_back = true}, &life));
    CHECK(test, life.ended == TIMEROW_CUT && life.whole_us == UINT32_MAX);
    CHECK_EQ_MEM(test, life.before, sizeof life.before, "0123456789ab", 12);
}

static void t_a_program_that_is_not_read_yet_is_named_later(ctest_t *test) {
    static const char UNKNOWN[TIMELIFE_DIGITS];
    timelife life;
    program_known = false;
    CHECK(test, switched((root_times_switch){.before = &BEFORE}, &life) && !memory.times.versioned);
    CHECK_EQ_MEM(test, life.host, sizeof life.host, UNKNOWN, sizeof UNKNOWN);
    CHECK_EQ_MEM(test, life.application, sizeof life.application, "ab0000000000", 12);
    program_known = true;
    CHECK(test, switched((root_times_switch){.before = &BEFORE}, &life) && memory.times.versioned);
    CHECK_EQ_MEM(test, life.host, sizeof life.host, PROGRAM, sizeof life.host);
}

static void t_nothing_is_written_when_no_times_are_kept(ctest_t *test) {
    const root_crew crew = {.world = &world, .memory = &memory, .program = "demo"};
    const root_times_switch how = {.before = &BEFORE};
    timelife life;
    CHECK(test, switched(how, &life));
    memory.times.running = false;
    root_times_switched(&crew, &how);
    CHECK_EQ_U64(test, memory.times.times.store.held, 1);
}

CTEST_SUITE("roottimes_switch",
            {"an_exchange_leaves_a_row_with_both_applications", t_an_exchange_leaves_a_row_with_both_applications},
            {"the_way_back_and_a_linked_application_are_told", t_the_way_back_and_a_linked_application_are_told},
            {"a_program_that_is_not_read_yet_is_named_later", t_a_program_that_is_not_read_yet_is_named_later},
            {"nothing_is_written_when_no_times_are_kept", t_nothing_is_written_when_no_times_are_kept})
