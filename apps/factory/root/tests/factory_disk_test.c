#include <stdbool.h>
#include <stdint.h>
#include <string.h>

#include "apps/factory/app/factory_app.h"
#include "apps/factory/root/factory_procs.h"
#include "apps/factory/root/factory_program.h"
#include "apps/factory/root/factory_root.h"
#include "apps/factory/root/factory_stream.h"
#include "apps/factory/root/tests/procs_twin.h"
#include "ctest/ctest.h"
#include "lib/base/core/buf.h"
#include "lib/base/core/str.h"
#include "lib/sim/hostsim/hostsim.h"
#include "lib/sim/hostsim/hostsim_unix.h"
#include "systems/factory_work/run/catalog/run_catalog.h"
#include "systems/factory_work/run/steps/steps.h"

enum {
    DISK_SETTINGS_BYTES = 1024,
    DISK_TICK_RUN_MS = 2500,
    DISK_HOLD_END_MS = 5000,
    DISK_HOUR_MS = 3600000,
    DISK_LONG_DIR_LEN = 54,
    DISK_WATCH_MAX_SEEN = 8
};

typedef struct fake_disk_binary {
    uint8_t kind;
    bool exec;
} fake_disk_binary;

typedef struct disk_log_scan {
    uint32_t starts;
    uint32_t watches;
    uint8_t watch_values[DISK_WATCH_MAX_SEEN];
    uint32_t watch_start[DISK_WATCH_MAX_SEEN];
    uint32_t wants;
    uint32_t wants_in_start[4];
    uint32_t wants_before_second_watch;
    uint32_t want_disk_program;
    uint32_t lost_disk;
    uint32_t exited_disk;
    bool saw_second_watch;
} disk_log_scan;

static const char disk_marker[] = "zzqxmarker";
static const char disk_program_name[] = "factory-disk-watch";
static const char disk_long_dir[] = "/srv/aaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaa";
static const simproc_program disk_exit_program = {
    .path = "/usr/bin/factory-disk", .end = SIMPROC_EXITS, .end_ms = 20};
static const simproc_program disk_hold_program = {
    .path = "/usr/bin/factory-disk", .end = SIMPROC_EXITS, .end_ms = DISK_HOLD_END_MS};
static hostsim sim_host;
static hostsim_unix twin;
static simproc procs_world;
static char settings[DISK_SETTINGS_BYTES];
static fake_disk_binary fake_disk;
static disk_log_scan scan;

_Static_assert(sizeof disk_long_dir - 1u == DISK_LONG_DIR_LEN, "long dir fixture must be 54 bytes");

static uint8_t disk_binary_kind(void *ctx, const char *path) {
    const fake_disk_binary *binary = ctx;
    (void)path;
    return binary->kind;
}

static bool disk_binary_exec(void *ctx, const char *path) {
    const fake_disk_binary *binary = ctx;
    (void)path;
    return binary->exec;
}

static const factory_program_sys fake_disk_sys = {
    .kind_of = disk_binary_kind,
    .can_exec = disk_binary_exec,
};

static void disk_parent_died(void *context) {
    simproc_parent_died(context);
}

static bool set_long_dir(void) {
    for (int index = 0; index + 1 < sim_host.words.count; index++) {
        if (strcmp(sim_host.words.words[index], "--dir") != 0) continue;
        memcpy(sim_host.word_bytes[index + 1], disk_long_dir, sizeof disk_long_dir);
        return true;
    }
    return false;
}

static const hostsim_process_ops disk_parent_died_ops = {.ended = disk_parent_died};

static bool start_disk_host(const simproc_program *program, bool long_dir) {
    hostsim_config given = {
        .root = &factory_root_config,
        .process_ended = &disk_parent_died_ops,
        .process_context = &procs_world,
    };
    if (!factory_drivers_ready() || !hostsim_init(&sim_host, &given)) return false;
    if (long_dir && !set_long_dir()) return false;
    hostsim_unix_init_clock(&twin, &sim_host.clock);
    factory_stream_use(hostsim_unix_table(), &twin);
    if (!procs_twin_use_program(&procs_world, &sim_host.clock, &fake_disk_sys, &fake_disk)) return false;
    if (program != NULL && !simproc_program_add(&procs_world, program)) return false;
    return hostsim_serve_keys(&sim_host) == 1 && hostsim_start(&sim_host) == HOSTSIM_RUNNING;
}

static bool restart_disk_host(bool crash, bool present, const simproc_program *program) {
    if (crash) {
        hostsim_crash(&sim_host);
    } else if (hostsim_stop(&sim_host) != ROOT_EXIT_OK) {
        return false;
    }
    hostsim_unix_crash(&twin);
    fake_disk = present ? (fake_disk_binary){FACTORY_PROGRAM_REGULAR, true}
                        : (fake_disk_binary){FACTORY_PROGRAM_MISSING, false};
    if (program != NULL && !simproc_program_add(&procs_world, program)) return false;
    return hostsim_start(&sim_host) == HOSTSIM_RUNNING;
}

static bool is_disk_program(const rawfile_record *record, const run_wanted *wanted) {
    size_t name_len = sizeof disk_program_name - 1u;
    if (wanted->program_bytes != name_len) return false;
    if (record->head.len < sizeof *wanted + name_len) return false;
    return memcmp(record->payload + sizeof *wanted, disk_program_name, name_len) == 0;
}

static void note_watch(const rawfile_record *record) {
    run_disk_watch watch;
    if (record->head.len < sizeof watch) return;
    memcpy(&watch, record->payload, sizeof watch);
    if (scan.watches < DISK_WATCH_MAX_SEEN) {
        scan.watch_values[scan.watches] = watch.watch;
        scan.watch_start[scan.watches] = scan.starts;
    }
    scan.watches++;
    if (scan.watches >= 2u) scan.saw_second_watch = true;
}

static void note_wanted(const rawfile_record *record) {
    run_wanted wanted;
    if (record->head.len < sizeof wanted) return;
    memcpy(&wanted, record->payload, sizeof wanted);
    if (!steps_is(wanted.run_id, STEPS_DISK, STEPS_DISK)) return;
    scan.wants++;
    if (is_disk_program(record, &wanted)) scan.want_disk_program++;
    if (scan.starts < 4u) scan.wants_in_start[scan.starts]++;
    if (scan.starts == 2u && !scan.saw_second_watch) scan.wants_before_second_watch++;
}

static void note_disk_ending(const rawfile_record *record) {
    run_lost lost;
    proc_exited exited;
    if (record->head.kind == RUN_LOST && record->head.len >= sizeof lost) {
        memcpy(&lost, record->payload, sizeof lost);
        if (steps_is(lost.run_id, STEPS_DISK, STEPS_DISK)) scan.lost_disk++;
    }
    if (record->head.kind == RUN_PROC_EXITED && record->head.len >= sizeof exited) {
        memcpy(&exited, record->payload, sizeof exited);
        if (steps_is(exited.run_id, STEPS_DISK, STEPS_DISK)) scan.exited_disk++;
    }
}

static bool scan_disk_record(void *context, const rawfile_record *record) {
    bool stored = record->type == RAWFILE_EVENT || record->type == RAWFILE_RECEIVED;
    (void)context;
    if (!stored || record->system != FACTORY_TASK + 1u) return true;
    if (record->head.kind == EV_KIND_STARTED) scan.starts++;
    if (record->head.kind == RUN_DISK_WATCH) note_watch(record);
    if (record->head.kind == RUN_WANTED) note_wanted(record);
    note_disk_ending(record);
    return true;
}

static bool stop_and_scan(void) {
    memset(&scan, 0, sizeof scan);
    if (hostsim_stop(&sim_host) != ROOT_EXIT_OK) return false;
    return hostsim_records(&sim_host, scan_disk_record, &scan) == RAWFILE_OK;
}

static bool disk_roots_given(const char *roots) {
    core_buf_t text;
    if (!core_buf_init(&text, settings, sizeof settings)) {
        return false;
    }
    core_buf_put_str(&text, core_str_from_cstr(sim_host.credentials));
    core_buf_put_str(&text, core_str_from_cstr("FACTORY_DISK_ROOTS="));
    core_buf_put_str(&text, core_str_from_cstr(roots));
    core_buf_put_str(&text, core_str_from_cstr("\n"));
    return core_buf_cstr(&text) != NULL && !core_buf_overflow(&text);
}

static bool disk_starts_with(const char *roots) {
    hostsim_config given = {.root = &factory_root_config};
    if (!factory_drivers_ready() || !hostsim_init(&sim_host, &given)) {
        return false;
    }
    if (roots != NULL) {
        given.credentials = settings;
        if (!disk_roots_given(roots) || !hostsim_init(&sim_host, &given)) {
            return false;
        }
    }
    hostsim_unix_init_clock(&twin, &sim_host.clock);
    factory_stream_use(hostsim_unix_table(), &twin);
    if (!procs_twin_use(&procs_world, &sim_host.clock)) {
        return false;
    }
    return hostsim_serve_keys(&sim_host) == 1 && hostsim_start(&sim_host) == HOSTSIM_RUNNING;
}

static bool disk_refused_with(const char *roots) {
    return !disk_starts_with(roots) &&
           hostsim_said(&sim_host, "FACTORY_DISK_ROOTS") == 1u &&
           hostsim_said(&sim_host, disk_marker) == 0u;
}

static void t_the_factory_starts_with_the_setting(ctest_t *test) {
    CHECK(test, disk_starts_with(NULL));
    CHECK(test, disk_starts_with("/srv/disk:50:1:mount:-private,/srv/other:20:0:!hidden"));
}

static void t_a_bad_disk_setting_stops_the_start_by_name(ctest_t *test) {
    CHECK(test, disk_refused_with("/srv/zzqxmarker:9:9"));
    CHECK(test, disk_refused_with("/srv/zzqxmarker:1:0,"));
    CHECK(test, disk_refused_with("/srv/zzqxmarker:1:0,/srv/zzqxmarker:2:1"));
    CHECK(test, disk_refused_with("/srv/zzqxmarker:1:0,/srv/b:1:0,/srv/c:1:0,/srv/d:1:0,/srv/e:1:0,/srv/f:1:0"));
    CHECK(test, disk_refused_with("/srv/hostsim/work:0:1"));
}

static void t_the_program_is_there_and_a_look_starts(ctest_t *test) {
    fake_disk = (fake_disk_binary){FACTORY_PROGRAM_REGULAR, true};
    CHECK(test, start_disk_host(&disk_exit_program, false));
    CHECK_EQ_I64(test, hostsim_run_for(&sim_host, DISK_TICK_RUN_MS), HOSTSIM_RUNNING);
    CHECK(test, stop_and_scan());
    CHECK_EQ_U64(test, scan.watches, 1u);
    CHECK_EQ_U64(test, scan.watch_values[0], RUN_DISK_WATCH_ON);
    CHECK(test, scan.wants >= 1u);
    CHECK_EQ_U64(test, scan.want_disk_program, scan.wants);
}

static void t_the_order_writes_off_before_any_look_after_restart(ctest_t *test) {
    fake_disk = (fake_disk_binary){FACTORY_PROGRAM_REGULAR, true};
    CHECK(test, start_disk_host(&disk_exit_program, false));
    CHECK_EQ_I64(test, hostsim_run_for(&sim_host, DISK_TICK_RUN_MS), HOSTSIM_RUNNING);
    CHECK(test, restart_disk_host(false, false, NULL));
    CHECK_EQ_I64(test, hostsim_run_for(&sim_host, DISK_HOUR_MS), HOSTSIM_RUNNING);
    CHECK(test, stop_and_scan());
    CHECK_EQ_U64(test, scan.watches, 2u);
    CHECK_EQ_U64(test, scan.watch_values[0], RUN_DISK_WATCH_ON);
    CHECK_EQ_U64(test, scan.watch_values[1], RUN_DISK_WATCH_NO_PROGRAM);
    CHECK_EQ_U64(test, scan.watch_start[1], 2u);
    CHECK_EQ_U64(test, scan.wants_before_second_watch, 0u);
    CHECK_EQ_U64(test, scan.wants_in_start[2], 0u);
}

static void t_a_running_look_finishes_when_the_program_is_gone(ctest_t *test) {
    fake_disk = (fake_disk_binary){FACTORY_PROGRAM_REGULAR, true};
    CHECK(test, start_disk_host(&disk_hold_program, false));
    CHECK_EQ_I64(test, hostsim_run_for(&sim_host, DISK_TICK_RUN_MS), HOSTSIM_RUNNING);
    CHECK(test, restart_disk_host(true, false, NULL));
    CHECK_EQ_I64(test, hostsim_run_for(&sim_host, DISK_HOUR_MS), HOSTSIM_RUNNING);
    CHECK(test, stop_and_scan());
    CHECK_EQ_U64(test, scan.watches, 2u);
    CHECK_EQ_U64(test, scan.watch_values[0], RUN_DISK_WATCH_ON);
    CHECK_EQ_U64(test, scan.watch_values[1], RUN_DISK_WATCH_NO_PROGRAM);
    CHECK_EQ_U64(test, scan.wants, 1u);
    CHECK_EQ_U64(test, scan.wants_in_start[1], 1u);
    CHECK_EQ_U64(test, scan.lost_disk + scan.exited_disk, 1u);
}

static void t_the_same_start_twice_writes_one_record(ctest_t *test) {
    fake_disk = (fake_disk_binary){FACTORY_PROGRAM_REGULAR, true};
    CHECK(test, start_disk_host(&disk_exit_program, false));
    CHECK_EQ_I64(test, hostsim_run_for(&sim_host, DISK_TICK_RUN_MS), HOSTSIM_RUNNING);
    CHECK(test, restart_disk_host(false, true, NULL));
    CHECK_EQ_I64(test, hostsim_run_for(&sim_host, DISK_TICK_RUN_MS), HOSTSIM_RUNNING);
    CHECK(test, stop_and_scan());
    CHECK_EQ_U64(test, scan.watches, 1u);
    CHECK_EQ_U64(test, scan.watch_values[0], RUN_DISK_WATCH_ON);
}

static void t_a_long_dir_records_three_and_never_looks(ctest_t *test) {
    fake_disk = (fake_disk_binary){FACTORY_PROGRAM_REGULAR, true};
    CHECK(test, start_disk_host(&disk_exit_program, true));
    CHECK_EQ_I64(test, hostsim_run_for(&sim_host, DISK_HOUR_MS), HOSTSIM_RUNNING);
    CHECK(test, stop_and_scan());
    CHECK_EQ_U64(test, scan.watches, 1u);
    CHECK_EQ_U64(test, scan.watch_values[0], RUN_DISK_WATCH_WORK_LONG);
    CHECK_EQ_U64(test, scan.wants, 0u);
}

static void t_the_program_returns_and_looks_begin_again(ctest_t *test) {
    fake_disk = (fake_disk_binary){FACTORY_PROGRAM_MISSING, false};
    CHECK(test, start_disk_host(&disk_exit_program, false));
    CHECK_EQ_I64(test, hostsim_run_for(&sim_host, DISK_TICK_RUN_MS), HOSTSIM_RUNNING);
    CHECK(test, restart_disk_host(false, true, NULL));
    CHECK_EQ_I64(test, hostsim_run_for(&sim_host, DISK_TICK_RUN_MS), HOSTSIM_RUNNING);
    CHECK(test, stop_and_scan());
    CHECK_EQ_U64(test, scan.watches, 2u);
    CHECK_EQ_U64(test, scan.watch_values[0], RUN_DISK_WATCH_NO_PROGRAM);
    CHECK_EQ_U64(test, scan.watch_values[1], RUN_DISK_WATCH_ON);
    CHECK_EQ_U64(test, scan.wants_in_start[1], 0u);
    CHECK(test, scan.wants_in_start[2] >= 1u);
}

CTEST_SUITE("factory_disk",
            {"the_factory_starts_with_the_setting", t_the_factory_starts_with_the_setting},
            {"a_bad_disk_setting_stops_the_start_by_name", t_a_bad_disk_setting_stops_the_start_by_name},
            {"the_program_is_there_and_a_look_starts", t_the_program_is_there_and_a_look_starts},
            {"the_order_writes_off_before_any_look_after_restart",
             t_the_order_writes_off_before_any_look_after_restart},
            {"a_running_look_finishes_when_the_program_is_gone",
             t_a_running_look_finishes_when_the_program_is_gone},
            {"the_same_start_twice_writes_one_record", t_the_same_start_twice_writes_one_record},
            {"a_long_dir_records_three_and_never_looks", t_a_long_dir_records_three_and_never_looks},
            {"the_program_returns_and_looks_begin_again", t_the_program_returns_and_looks_begin_again})
