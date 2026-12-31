#include <string.h>

#include "ctest/ctest.h"
#include "lib/sim/hostsim/tests/times_life_kit.h"

enum { SLICES_NEVER = 1000, CALLS = 5, BETWEEN_CALLS_MS = 200, PATIENCE_MS = 30000, HOURS_THREE_MS = 10800000 };

static void t_a_program_says_when_it_serves_and_when_it_stops(ctest_t *test) {
    size_t bytes = 0;
    CHECK(test, times_fx_served_and_stopped(false, &bytes));
    CHECK_EQ_U64(test, times_fx_rows_read(), 1);
    CHECK_EQ_U64(test, times_fx.lives_read, 3);
    CHECK(test, times_fx.lives[0].kind == TIMELIFE_START && times_fx.lives[1].kind == TIMELIFE_VERSION && times_fx.lives[2].kind == TIMELIFE_STOP);
    CHECK(test, times_fx.lives[0].log_bytes > 0 && times_fx.lives[0].log_bytes < bytes);
    CHECK_EQ_U64(test, times_fx.lives[2].log_bytes, bytes);
    CHECK(test, times_fx.lives[0].began_us <= times_fx.rows[0].began_us && times_fx.lives[2].began_us > times_fx.rows[0].began_us);
}

static uint32_t sizes_at_the_hour(void) {
    static const int64_t HOUR_US = 3600000000;
    static const int64_t LATE_US = 120000000;
    uint32_t count = 0;
    for (uint32_t index = 0; index < times_fx.lives_read; index++) {
        if (times_fx.lives[index].kind == TIMELIFE_SIZE && times_fx.lives[index].log_bytes > 0 && times_fx.lives[index].began_us % HOUR_US < LATE_US) count++;
    }
    return count;
}

static void t_a_running_program_writes_the_size_of_the_file_once_an_hour(ctest_t *test) {
    CHECK(test, times_fx_ready(true) && times_fx_running());
    CHECK_EQ_I64(test, hostsim_run_for(&j1_sim, HOURS_THREE_MS), HOSTSIM_RUNNING);
    times_fx_stopped_in_order();
    CHECK_EQ_U64(test, times_fx_rows_read(), 0);
    CHECK_EQ_U64(test, times_fx.lives_read, 6);
    CHECK_EQ_U64(test, sizes_at_the_hour(), 3);
}

static void t_the_version_follows_the_start_and_no_call_waits_for_it(ctest_t *test) {
    CHECK(test, times_fx_ready(true) && hostsim_start(&j1_sim) == HOSTSIM_RUNNING && times_fx.slices_left > 1);
    times_fx.client_that_waits = j1_call("alpha", "service_reader");
    CHECK(test, hostsim_settle(&j1_sim) == HOSTSIM_RUNNING && times_fx_answered(times_fx.client_that_waits));
    times_fx_stopped_in_order();
    CHECK_EQ_U64(test, times_fx_rows_read(), 1);
    CHECK_EQ_U64(test, times_fx.lives_read, 3);
    CHECK_EQ_U64(test, timelife_text(times_fx.lives[0].host).len, 0);
    CHECK(test, core_str_eq(timelife_text(times_fx.lives[1].host), core_str_from_cstr("0123456789ab")));
    CHECK(test, core_str_eq(timelife_text(times_fx.lives[2].application), core_str_from_cstr("0123456789ab")));
    CHECK_EQ_U64(test, times_fx.slices_left, 0);
    CHECK_EQ_U64(test, times_fx.slices_beside_a_call, 0);
}

static void t_an_open_connection_does_not_keep_the_version_away(ctest_t *test) {
    uint32_t idle;
    CHECK(test, times_fx_ready(true) && hostsim_start(&j1_sim) == HOSTSIM_RUNNING);
    idle = hostsim_client_at(&j1_sim, hostsim_now(&j1_sim), NULL, 0);
    times_fx.slices_left = TIMES_FX_SLICES;
    for (uint32_t call = 0; call < CALLS; call++) {
        const uint32_t client = j1_call("alpha", "service_reader");
        CHECK(test, client < HOSTSIM_CLIENTS && hostsim_run_for(&j1_sim, BETWEEN_CALLS_MS) == HOSTSIM_RUNNING && times_fx_answered(client));
    }
    CHECK(test, idle > 0 && !hostsim_settled(&j1_sim, idle) && j1_sim.memory.times.calls->conns[0].used);
    CHECK_EQ_U64(test, times_fx.slices_left, 0);
    times_fx_end();
    CHECK_EQ_U64(test, times_fx_rows_read(), CALLS);
}

static void t_after_30_seconds_the_version_waits_for_nobody(ctest_t *test) {
    const uint32_t held = REQTIME_CONNS - 1;
    uint32_t before;
    CHECK(test, times_fx_ready(true) && hostsim_start(&j1_sim) == HOSTSIM_RUNNING);
    reqtime_accepted(j1_sim.memory.times.calls, held);
    reqtime_taken(j1_sim.memory.times.calls, held, core_str_from_cstr("POST /mcp"));
    before = times_fx.slices_left;
    CHECK(test, hostsim_run_for(&j1_sim, PATIENCE_MS - TIMES_FX_AFTER_MS) == HOSTSIM_RUNNING);
    CHECK(test, before > 0 && times_fx.slices_left == before);
    CHECK(test, hostsim_run_for(&j1_sim, TIMES_FX_AFTER_MS + TIMES_FX_AFTER_MS) == HOSTSIM_RUNNING);
    CHECK_EQ_U64(test, times_fx.slices_left, 0);
    times_fx_end();
    CHECK(test, times_fx_rows_read() == 0 && times_fx.lives_read == 2 && times_fx.lives[1].kind == TIMELIFE_VERSION);
}

static void t_an_application_from_a_file_is_named_apart_from_its_program(ctest_t *test) {
    size_t bytes = 0;
    CHECK(test, times_fx_served_and_stopped(true, &bytes));
    CHECK_EQ_U64(test, times_fx_rows_read(), 1);
    CHECK_EQ_U64(test, times_fx.lives_read, 3);
    CHECK_EQ_U64(test, timelife_text(times_fx.lives[0].host).len, 0);
    for (size_t index = 0; index < 3; index++) {
        CHECK(test, index == 0 || core_str_eq(timelife_text(times_fx.lives[index].host), core_str_from_cstr("0123456789ab")));
        CHECK(test, core_str_eq(timelife_text(times_fx.lives[index].application), core_str_from_cstr("fedcba987654")));
    }
}

static void t_a_program_that_ends_early_leaves_its_start(ctest_t *test) {
    CHECK(test, times_fx_ready(true));
    times_fx.slices_left = SLICES_NEVER;
    CHECK_EQ_I64(test, hostsim_start(&j1_sim), HOSTSIM_RUNNING);
    times_fx_end();
    CHECK_EQ_U64(test, times_fx_rows_read(), 0);
    CHECK_EQ_U64(test, times_fx.lives_read, 1);
    CHECK(test, times_fx.lives[0].kind == TIMELIFE_START && timelife_text(times_fx.lives[0].host).len == 0);
}

CTEST_SUITE("hostsim_times_life",
            {"a_running_program_writes_the_size_of_the_file_once_an_hour", t_a_running_program_writes_the_size_of_the_file_once_an_hour},
            {"a_program_says_when_it_serves_and_when_it_stops", t_a_program_says_when_it_serves_and_when_it_stops},
            {"an_application_from_a_file_is_named_apart_from_its_program", t_an_application_from_a_file_is_named_apart_from_its_program},
            {"the_version_follows_the_start_and_no_call_waits_for_it", t_the_version_follows_the_start_and_no_call_waits_for_it},
            {"an_open_connection_does_not_keep_the_version_away", t_an_open_connection_does_not_keep_the_version_away},
            {"after_30_seconds_the_version_waits_for_nobody", t_after_30_seconds_the_version_waits_for_nobody},
            {"a_program_that_ends_early_leaves_its_start", t_a_program_that_ends_early_leaves_its_start})
