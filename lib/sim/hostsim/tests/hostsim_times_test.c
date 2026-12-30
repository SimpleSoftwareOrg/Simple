#include <string.h>

#include "ctest/ctest.h"
#include "lib/drv/reqtime/row/timerow.h"
#include "lib/sim/hostsim/tests/j1.h"
#include "lib/sim/simfs/simfs.h"

enum { DISK_FILES = 4, DISK_BYTES = 65536, DISK_ROOM = 131072, EVENT_BYTES = 8388608, ROWS = 64, AFTER_MS = 11000, MICROS_PER_MILLI = 1000 };

typedef enum { FOLDER_GIVEN = 0, FOLDER_REFUSED } folder_kind;

typedef struct events_copy {
    unsigned char bytes[EVENT_BYTES];
    size_t len;
} events_copy;

static const char TODAY[] = "times-2027-01-15.rows";

static bool (*open_before)(void *context, uint8_t place, const char *path, ports_kfs_t *files);
static folder_kind folder;
static uint64_t micros_a_look;
static uint64_t micros_more;
static uint32_t folders_opened;
static simfs_t disk;
static _Alignas(16) unsigned char disk_room[DISK_ROOM];
static events_copy without_times;
static events_copy with_times;
static timerow rows[ROWS];

static bool open_with_times(void *context, uint8_t place, const char *path, ports_kfs_t *files) {
    if (place != ROOT_PLACE_TIMES) return open_before(context, place, path, files);
    folders_opened++;
    if (folder == FOLDER_REFUSED || strcmp(path, "/srv/hostsim/times") != 0) return false;
    *files = simfs_port(&disk);
    return true;
}

static uint64_t now_us(void *context) {
    const hostsim *sim = context;
    micros_more += micros_a_look;
    return hostsim_now(sim) * MICROS_PER_MILLI + micros_more;
}

static bool ready(bool wanted) {
    if (!j1_init() || !simfs_init(&disk, disk_room, sizeof disk_room, DISK_FILES, DISK_BYTES)) return false;
    open_before = j1_sim.world.open;
    j1_sim.world.open = open_with_times;
    j1_sim.world.micros = (reqtime_clock){.context = &j1_sim, .now_us = now_us};
    j1_root.request_times = wanted;
    folder = FOLDER_GIVEN;
    micros_a_look = 0;
    micros_more = 0;
    folders_opened = 0;
    return true;
}

static bool settings_more(const char *more) {
    ports_kfs_t files = hostsim_files(&j1_sim, HOSTSIM_PLACE_SECRETS);
    static char text[HOSTSIM_CREDENTIALS_BYTES];
    core_buf_t line;
    if (!core_buf_init(&line, text, sizeof text)) return false;
    core_buf_put_str(&line, core_str_from_cstr(j1_sim.credentials));
    core_buf_put_str(&line, core_str_from_cstr(more));
    if (core_buf_overflow(&line)) return false;
    return files.ops->replace(files.ctx, core_str_from_cstr("credentials"), text, core_buf_len(&line), 0600) == PORTS_KFS_OK;
}

static bool answered(uint32_t client) {
    core_str_t answer = hostsim_answer_of(&j1_sim, client);
    return core_str_find(answer, core_str_from_cstr("answered by system")) != CORE_NPOS;
}

static bool served(void) {
    uint32_t first;
    uint32_t second;
    if (hostsim_start(&j1_sim) != HOSTSIM_RUNNING || hostsim_settle(&j1_sim) != HOSTSIM_RUNNING) return false;
    first = j1_call("alpha", "service_reader");
    if (hostsim_settle(&j1_sim) != HOSTSIM_RUNNING) return false;
    second = j1_call("beta", "service_reader");
    if (hostsim_run_for(&j1_sim, AFTER_MS) != HOSTSIM_RUNNING) return false;
    return answered(first) && answered(second) && hostsim_stop(&j1_sim) == ROOT_EXIT_OK;
}

static bool events_kept(events_copy *copy) {
    ports_kfs_t files = hostsim_files(&j1_sim, HOSTSIM_PLACE_DATA);
    return files.ops->read_all(files.ctx, core_str_from_cstr("events.raw"), copy->bytes, sizeof copy->bytes, &copy->len) == PORTS_KFS_OK;
}

static uint32_t rows_read(void) {
    static unsigned char bytes[ROWS * TIMEROW_BYTES];
    ports_kfs_t files = simfs_port(&disk);
    uint32_t count = 0;
    size_t len = 0;
    if (files.ops->read_all(files.ctx, core_str_from_cstr(TODAY), bytes, sizeof bytes, &len) != PORTS_KFS_OK) return 0;
    while (count < len / TIMEROW_BYTES && timerow_read(bytes + (size_t)count * TIMEROW_BYTES, &rows[count])) count++;
    return count * TIMEROW_BYTES == len ? count : 0;
}

static const timerow *row_named(uint32_t count, const char *name) {
    for (uint32_t index = 0; index < count; index++) {
        if (core_str_eq((core_str_t){rows[index].name, rows[index].name_bytes}, core_str_from_cstr(name))) return &rows[index];
    }
    return NULL;
}

static void t_the_event_file_is_the_same_with_and_without_times(ctest_t *test) {
    evreplay_report report;
    CHECK(test, ready(false) && served() && events_kept(&without_times));
    CHECK_EQ_U64(test, folders_opened, 0);
    CHECK(test, ready(true) && served() && events_kept(&with_times));
    CHECK_EQ_U64(test, folders_opened, 1);
    CHECK(test, rows_read() > 0);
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
    CHECK(test, ready(true) && served());
    count = rows_read();
    CHECK_EQ_U64(test, count, 2);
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

static void t_a_slow_program_tells_its_long_turns(ctest_t *test) {
    const timerow *slow = NULL;
    uint32_t count;
    CHECK(test, ready(true));
    micros_a_look = 40000;
    CHECK(test, served());
    count = rows_read();
    for (uint32_t index = 0; index < count; index++) {
        if (rows[index].kind == TIMEROW_TURN) slow = &rows[index];
    }
    CHECK(test, slow != NULL && slow->name_bytes > 0 && slow->longest_us > 0);
}

static void t_a_refused_folder_stops_nothing(ctest_t *test) {
    CHECK(test, ready(true));
    folder = FOLDER_REFUSED;
    CHECK(test, served());
    CHECK_EQ_U64(test, hostsim_said(&j1_sim, "request times are not kept: the folder cannot be opened"), 1);
    CHECK_EQ_U64(test, rows_read(), 0);
}

static void t_a_full_disk_stops_nothing_and_is_told_once(ctest_t *test) {
    const simfs_fault_t full = {.kind = SIMFS_FAULT_NO_SPACE, .arg = 0};
    CHECK(test, ready(true) && simfs_fault(&disk, &full));
    CHECK(test, served());
    CHECK_EQ_U64(test, hostsim_said(&j1_sim, "request times are not kept: the file cannot be written"), 1);
    CHECK_EQ_U64(test, rows_read(), 0);
}

static void t_one_line_of_the_settings_switches_them_off(ctest_t *test) {
    CHECK(test, ready(true) && settings_more("REQUEST_TIMES=off\n"));
    CHECK(test, served());
    CHECK_EQ_U64(test, folders_opened, 0);
    CHECK_EQ_U64(test, rows_read(), 0);
}

CTEST_SUITE("hostsim_times",
            {"the_event_file_is_the_same_with_and_without_times", t_the_event_file_is_the_same_with_and_without_times},
            {"every_call_leaves_one_row_with_its_name", t_every_call_leaves_one_row_with_its_name},
            {"a_slow_program_tells_its_long_turns", t_a_slow_program_tells_its_long_turns},
            {"a_refused_folder_stops_nothing", t_a_refused_folder_stops_nothing},
            {"a_full_disk_stops_nothing_and_is_told_once", t_a_full_disk_stops_nothing_and_is_told_once},
            {"one_line_of_the_settings_switches_them_off", t_one_line_of_the_settings_switches_them_off})
