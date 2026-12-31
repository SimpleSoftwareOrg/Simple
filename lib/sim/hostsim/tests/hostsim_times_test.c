#include <string.h>

#include "ctest/ctest.h"
#include "lib/sim/hostsim/tests/times_life_kit.h"

enum { EVENT_BYTES = 8388608 };

typedef struct events_copy {
    unsigned char bytes[EVENT_BYTES];
    size_t len;
} events_copy;

static events_copy without_times;
static events_copy with_times;

static bool settings_more(const char *more) {
    ports_kfs_t secrets = hostsim_files(&j1_sim, HOSTSIM_PLACE_SECRETS);
    static char text[HOSTSIM_CREDENTIALS_BYTES];
    core_buf_t line;
    if (!core_buf_init(&line, text, sizeof text)) return false;
    core_buf_put_str(&line, core_str_from_cstr(j1_sim.credentials));
    core_buf_put_str(&line, core_str_from_cstr(more));
    if (core_buf_overflow(&line)) return false;
    return secrets.ops->replace(secrets.ctx, core_str_from_cstr("credentials"), (ports_bytes_t){text, core_buf_len(&line)}, 0600) == PORTS_KFS_OK;
}


static bool events_kept(events_copy *copy) {
    ports_kfs_t data = hostsim_files(&j1_sim, HOSTSIM_PLACE_DATA);
    return data.ops->read_all(data.ctx, core_str_from_cstr("events.raw"), (ports_room_t){copy->bytes, sizeof copy->bytes}, &copy->len) == PORTS_KFS_OK;
}


static const timerow *row_named(uint32_t count, const char *name) {
    for (uint32_t index = 0; index < count; index++) {
        if (core_str_eq((core_str_t){times_fx.rows[index].name, times_fx.rows[index].name_bytes}, core_str_from_cstr(name))) return &times_fx.rows[index];
    }
    return NULL;
}

static void t_the_event_file_is_the_same_with_and_without_times(ctest_t *test) {
    evreplay_report report;
    CHECK(test, times_fx_ready(false) && times_fx_served() && events_kept(&without_times));
    CHECK_EQ_U64(test, times_fx.folders_opened, 0);
    CHECK_EQ_U64(test, times_fx_rows_read(), 0);
    CHECK(test, times_fx_ready(true) && times_fx_served() && events_kept(&with_times));
    CHECK_EQ_U64(test, times_fx.folders_opened, 1);
    CHECK(test, times_fx_rows_read() > 0);
    CHECK(test, with_times.len > 0);
    CHECK_EQ_U64(test, with_times.len, without_times.len);
    CHECK(test, memcmp(with_times.bytes, without_times.bytes, with_times.len) == 0);
    memset(&report, 0, sizeof report);
    CHECK_EQ_I64(test, hostsim_replay(&j1_sim, &report), EVREPLAY_SAME);
}

static void t_every_call_leaves_one_row_with_its_name(ctest_t *test) {
    const timerow *alpha;
    const timerow *beta;
    uint32_t count;
    CHECK(test, times_fx_ready(true) && times_fx_served());
    count = times_fx_rows_read();
    CHECK_EQ_U64(test, count, 2);
    CHECK_EQ_U64(test, times_fx.folder_syncs, 0);
    alpha = row_named(count, "alpha.echo");
    beta = row_named(count, "beta.echo");
    CHECK(test, alpha != NULL && beta != NULL);
    if (alpha == NULL || beta == NULL) return;
    CHECK_EQ_U64(test, alpha->kind, TIMEROW_CALL);
    CHECK_EQ_U64(test, alpha->status, 200);
    CHECK_EQ_U64(test, alpha->ended, TIMEROW_WHOLE);
    CHECK_EQ_U64(test, alpha->failed, 0);
    CHECK(test, alpha->bytes_in > 0 && alpha->bytes_out > 0);
    CHECK(test, beta->began_us >= alpha->began_us);
}

static const timerow *last_slow_turn(uint32_t count) {
    const timerow *slow = NULL;
    for (uint32_t index = 0; index < count; index++) {
        if (times_fx.rows[index].kind == TIMEROW_TURN) slow = &times_fx.rows[index];
    }
    return slow;
}

static const timerow *last_with_a_call(uint32_t count) {
    const timerow *outside = NULL;
    for (uint32_t index = 0; index < count; index++) {
        if (times_fx.rows[index].calls > 0) outside = &times_fx.rows[index];
    }
    return outside;
}

static void t_a_slow_program_tells_its_long_turns(ctest_t *test) {
    const timerow *slow;
    const timerow *outside;
    uint32_t count;
    CHECK(test, times_fx_ready(true));
    times_fx.micros_a_look = 40000;
    CHECK(test, times_fx_served());
    count = times_fx_rows_read();
    slow = last_slow_turn(count);
    outside = last_with_a_call(count);
    CHECK(test, slow != NULL && slow->name_bytes > 0 && slow->longest_us > 0);
    CHECK(test, outside != NULL && outside->outside_us >= (uint32_t)times_fx.micros_a_look);
}

static void t_a_refused_folder_stops_nothing(ctest_t *test) {
    CHECK(test, times_fx_ready(true));
    times_fx.folder = TIMES_FX_FOLDER_REFUSED;
    CHECK(test, times_fx_served());
    CHECK_EQ_U64(test, hostsim_said(&j1_sim, "request times are not kept: the folder cannot be opened"), 1);
    CHECK_EQ_U64(test, times_fx_rows_read(), 0);
}

static void t_a_full_disk_stops_nothing_and_is_told_once(ctest_t *test) {
    CHECK(test, times_fx_ready(true));
    times_fx.disk_full = true;
    CHECK(test, times_fx_served());
    CHECK_EQ_U64(test, hostsim_said(&j1_sim, "request times are not kept: the file cannot be written"), 1);
    CHECK_EQ_U64(test, times_fx_rows_read(), 0);
}

static void t_every_time_it_stops_working_is_told_once(ctest_t *test) {
    static const char LINE[] = "request times are not kept: the file cannot be written";
    CHECK(test, times_fx_ready(true) && times_fx_running());
    times_fx.disk_full = true;
    CHECK(test, times_fx_call_then_wait() && times_fx_call_then_wait());
    CHECK(test, times_fx.folder_writes >= 2);
    CHECK_EQ_U64(test, hostsim_said(&j1_sim, LINE), 1);
    times_fx.disk_full = false;
    CHECK(test, times_fx_call_then_wait());
    times_fx.disk_full = true;
    CHECK(test, times_fx_call_then_wait() && times_fx_call_then_wait());
    CHECK_EQ_U64(test, hostsim_said(&j1_sim, LINE), 2);
    CHECK_EQ_I64(test, hostsim_stop(&j1_sim), ROOT_EXIT_OK);
    CHECK_EQ_U64(test, times_fx_rows_read(), 1);
}

static void t_nothing_is_written_while_the_disk_is_short_of_space(ctest_t *test) {
    CHECK(test, times_fx_answered_and_no_room());
    CHECK_EQ_U64(test, times_fx.folder_writes, 0);
    hostsim_room_back(&j1_sim);
    CHECK_EQ_I64(test, hostsim_run_for(&j1_sim, TIMES_FX_AFTER_MS), HOSTSIM_RUNNING);
    CHECK_EQ_U64(test, times_fx.folder_writes, 1);
    CHECK_EQ_I64(test, hostsim_stop(&j1_sim), ROOT_EXIT_OK);
    CHECK_EQ_U64(test, times_fx_rows_read(), 1);
}

static void t_nothing_is_written_at_the_end_without_space(ctest_t *test) {
    CHECK(test, times_fx_answered_and_no_room());
    times_fx_end();
    CHECK_EQ_U64(test, times_fx.folder_writes, 0);
    CHECK_EQ_U64(test, times_fx_rows_read(), 0);
}

static void t_the_end_writes_what_is_held(ctest_t *test) {
    CHECK(test, times_fx_ready(true) && times_fx_running());
    CHECK(test, j1_call("alpha", "service_reader") < HOSTSIM_CLIENTS);
    CHECK_EQ_I64(test, hostsim_settle(&j1_sim), HOSTSIM_RUNNING);
    CHECK_EQ_U64(test, times_fx.folder_writes, 0);
    times_fx_end();
    times_fx_end();
    CHECK_EQ_U64(test, times_fx.folder_writes, 1);
    CHECK_EQ_U64(test, times_fx_rows_read(), 1);
    CHECK_EQ_U64(test, times_fx.lives_read, 2);
}

static void t_a_new_folder_is_for_the_program_alone(ctest_t *test) {
    CHECK(test, times_fx_ready(true));
    times_fx.folder = TIMES_FX_FOLDER_ABSENT;
    CHECK(test, times_fx_served());
    CHECK_EQ_U64(test, times_fx.folder_mode, 0700);
    CHECK_EQ_U64(test, times_fx.folders_opened, 2);
    CHECK_EQ_U64(test, times_fx_rows_read(), 2);
}

static void t_one_line_of_the_settings_switches_them_off(ctest_t *test) {
    CHECK(test, times_fx_ready(true) && settings_more("REQUEST_TIMES=off\n"));
    CHECK(test, times_fx_served());
    CHECK_EQ_U64(test, times_fx.folders_opened, 0);
    CHECK_EQ_U64(test, times_fx_rows_read(), 0);
}

CTEST_SUITE("hostsim_times",
            {"the_event_file_is_the_same_with_and_without_times", t_the_event_file_is_the_same_with_and_without_times},
            {"every_call_leaves_one_row_with_its_name", t_every_call_leaves_one_row_with_its_name},
            {"a_slow_program_tells_its_long_turns", t_a_slow_program_tells_its_long_turns},
            {"a_refused_folder_stops_nothing", t_a_refused_folder_stops_nothing},
            {"a_full_disk_stops_nothing_and_is_told_once", t_a_full_disk_stops_nothing_and_is_told_once},
            {"every_time_it_stops_working_is_told_once", t_every_time_it_stops_working_is_told_once},
            {"nothing_is_written_while_the_disk_is_short_of_space", t_nothing_is_written_while_the_disk_is_short_of_space},
            {"nothing_is_written_at_the_end_without_space", t_nothing_is_written_at_the_end_without_space},
            {"the_end_writes_what_is_held", t_the_end_writes_what_is_held},
            {"a_new_folder_is_for_the_program_alone", t_a_new_folder_is_for_the_program_alone},
            {"one_line_of_the_settings_switches_them_off", t_one_line_of_the_settings_switches_them_off})
