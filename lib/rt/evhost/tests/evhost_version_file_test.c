#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>
#include <string.h>

#include "ctest/ctest.h"
#include "lib/rt/evhost/tests/crash.h"
#include "lib/rt/evhost/tests/version_kit.h"
#include "lib/rt/evreplay/evreplay.h"

enum {
    BEFORE_BYTES = 4152,
    BEFORE_CRC = 2101836604,
    BEFORE_OPENS = 2,
    ENTRIES_BEFORE = 2,
    ENTRIES_NOW = 3,
    ENTRIES_LATER = 4,
    KIND_LATER = 3,
    REPLAY_MEMORY = 1024 * 1024,
    REPLAY_ROWS = 64,
    REPLAY_SCRATCH = 64
};

static evhost_config config;
static evhost_report report;
static evreplay replay;
static _Alignas(8) unsigned char file_bytes[BEFORE_BYTES];

static evreplay_rc replay_now(evreplay_report *replayed) {
    static rawfile_guard guard;
    static _Alignas(8) unsigned char memory[REPLAY_MEMORY];
    static _Alignas(8) unsigned char scratch[REPLAY_SCRATCH];
    static evplan_kind kinds[REPLAY_ROWS];
    static evplan_ref refs[REPLAY_ROWS];
    static evplan_instance instances[8];
    evreplay_config replay_config = {.application = &pair_application, .file_name = core_str_from_cstr("events"),
                                     .guard = &guard, .tables = {kinds, REPLAY_ROWS, refs, REPLAY_ROWS, instances, 8},
                                     .memory = memory, .memory_bytes = sizeof memory, .scratch = scratch,
                                     .scratch_bytes = sizeof scratch, .group_bytes = KIT_GROUP_BYTES,
                                     .window_bytes = KIT_WINDOW_BYTES};
    replay_config.files = simfs_port(&kit_fs);
    return evreplay_run(&replay, &replay_config, replayed);
}

static void two_programs(ctest_t *test) {
    evhost_kit_reset();
    config = version_kit_config(VERSION_FIRST);
    CHECK(test, version_kit_run(&config, 3));
    config = version_kit_config(VERSION_SECOND);
    CHECK(test, version_kit_run(&config, 4));
}

static void t_a_host_without_digests_writes_the_bytes_of_the_build_before(ctest_t *test) {
    uint64_t size = 0;
    evhost_kit_reset();
    crash_first_process();
    CHECK_EQ_U64(test, version_kit_rows(ENTRIES_NOW, ENTRIES_BEFORE), BEFORE_OPENS * VERSION_SYSTEMS);
    CHECK_EQ_U64(test, kit_file_size(), BEFORE_BYTES);
    CHECK(test, kit_read_file(file_bytes, sizeof file_bytes, &size));
    CHECK_EQ_U64(test, rawfile_crc32c(file_bytes, sizeof file_bytes), BEFORE_CRC);
}

static void t_a_numbered_file_replays_same(ctest_t *test) {
    evreplay_report replayed;
    uint32_t count;
    two_programs(test);
    count = kit_walk();
    CHECK_EQ_I64(test, replay_now(&replayed), EVREPLAY_SAME);
    CHECK_EQ_U64(test, replayed.records, count);
    CHECK_EQ_U64(test, kit_count_kind(count, FRONT, EV_KIND_VERSION), 2);
}

static void t_the_build_before_reads_the_file(ctest_t *test) {
    desk_tally front;
    work_sum back;
    two_programs(test);
    front = *pair_front_state();
    back = *pair_back_state();
    CHECK_EQ_U64(test, version_kit_rows(ENTRIES_NOW, ENTRIES_LATER), 2 * VERSION_SYSTEMS);
    CHECK(test, version_kit_rename(EV_KIND_VERSION, KIND_LATER));
    pair_reset();
    config = evhost_kit_config(&pair_application);
    CHECK_EQ_I64(test, evhost_kit_open(&config, &report), EVHOST_OK);
    CHECK_EQ_U64(test, report.skipped, 4);
    CHECK_EQ_U64(test, report.ahead_catalogs, VERSION_SYSTEMS);
    CHECK_EQ_U64(test, report.skipped_kind_count, VERSION_SYSTEMS);
    CHECK_EQ_U64(test, report.skipped_kinds[FRONT].kind, KIND_LATER);
    CHECK_EQ_U64(test, report.skipped_kinds[FRONT].count, 2);
    CHECK_EQ_U64(test, pair_front_state()->starts, front.starts + 1u);
    CHECK_EQ_U64(test, pair_back_state()->starts, back.starts + 1u);
    pair_front_state()->starts = front.starts;
    pair_back_state()->starts = back.starts;
    CHECK_EQ_MEM(test, pair_front_state(), sizeof front, &front, sizeof front);
    CHECK_EQ_MEM(test, pair_back_state(), sizeof back, &back, sizeof back);
    evhost_close(&kit_host);
}

CTEST_SUITE("evhost_version_file",
            {"a_host_without_digests_writes_the_bytes_of_the_build_before",
             t_a_host_without_digests_writes_the_bytes_of_the_build_before},
            {"a_numbered_file_replays_same", t_a_numbered_file_replays_same},
            {"the_build_before_reads_the_file", t_the_build_before_reads_the_file})
