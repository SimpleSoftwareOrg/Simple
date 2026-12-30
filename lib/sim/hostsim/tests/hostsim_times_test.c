#define _POSIX_C_SOURCE 200809L
#include <errno.h>
#include <fcntl.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <unistd.h>

#include "ctest/ctest.h"
#include "lib/io/reqtime/row/timerow.h"
#include "lib/sim/hostsim/tests/j1.h"

enum { PATH_BYTES = 512, EVENT_BYTES = 8388608, ROWS = 512, FOLDER_MODE = 0700, AFTER_MS = 11000 };

typedef enum { FOLDER_GIVEN = 0, FOLDER_REFUSED } folder_kind;

typedef struct events_copy {
    unsigned char bytes[EVENT_BYTES];
    size_t len;
} events_copy;

static const char TODAY[] = "times-2027-01-15.rows";

static const int64_t MILLIS = 1000;
static const int64_t MICROS = 1000000;
static const int64_t NANOS = 1000;

static folder_kind folder;
static bool disk_full;
static int64_t micros_a_look;
static int64_t micros_more;
static uint32_t folders_opened;
static char path_of_folder[PATH_BYTES];
static posix_clock_t clock;
static posix_fs_t files;
static posix_fs_sys_t folder_system;
static events_copy without_times;
static events_copy with_times;
static timerow rows[ROWS];

static int64_t read_clock(void *context, int clock_id, int64_t *sec, int64_t *nsec) {
    const hostsim *sim = context;
    int64_t millis = clock_id == POSIX_CLOCK_REALTIME ? hostsim_wall_ms(sim) : (int64_t)hostsim_now(sim);
    int64_t micros;
    micros_more += micros_a_look;
    micros = millis * MILLIS + micros_more;
    *sec = micros / MICROS;
    *nsec = micros % MICROS * NANOS;
    return 0;
}

static const posix_clock_sys_t CLOCK = {.gettime = read_clock};

static int64_t open_folder(void *context, const char *path) {
    int descriptor;
    (void)context;
    folders_opened++;
    if (folder == FOLDER_REFUSED || strcmp(path, "/srv/hostsim/times") != 0) return -EACCES;
    descriptor = open(path_of_folder, O_RDONLY | O_DIRECTORY | O_CLOEXEC);
    return descriptor < 0 ? -EACCES : descriptor;
}

static int64_t make_folder(void *context, const char *path, unsigned mode) {
    (void)context;
    (void)mode;
    return strcmp(path, "/srv/hostsim/times") == 0 ? -EEXIST : -EACCES;
}

static int64_t write_or_full(void *context, int descriptor, const void *bytes, size_t len) {
    ssize_t taken = disk_full ? -1 : write(descriptor, bytes, len);
    (void)context;
    return taken < 0 ? -ENOSPC : taken;
}

static bool folder_ready(void) {
    const char *directory = getenv("TMPDIR");
    int len = snprintf(path_of_folder, sizeof path_of_folder, "%s/times-XXXXXX", directory == NULL ? "/tmp" : directory);
    return len > 0 && len < PATH_BYTES && mkdtemp(path_of_folder) != NULL;
}

static bool ready(bool wanted) {
    if (!j1_init() || !folder_ready() || !posix_clock_init(&clock, &CLOCK, &j1_sim)) return false;
    folder_system = posix_fs_sys_libc;
    folder_system.open_dir = open_folder;
    folder_system.mkdir = make_folder;
    folder_system.write = write_or_full;
    j1_sim.world.times = (root_times_ports){.clock = &clock, .folder = &files, .system = &folder_system};
    j1_root.request_times = wanted;
    folder = FOLDER_GIVEN;
    disk_full = false;
    micros_a_look = 0;
    micros_more = 0;
    folders_opened = 0;
    return true;
}

static bool settings_more(const char *more) {
    ports_kfs_t secrets = hostsim_files(&j1_sim, HOSTSIM_PLACE_SECRETS);
    static char text[HOSTSIM_CREDENTIALS_BYTES];
    core_buf_t line;
    if (!core_buf_init(&line, text, sizeof text)) return false;
    core_buf_put_str(&line, core_str_from_cstr(j1_sim.credentials));
    core_buf_put_str(&line, core_str_from_cstr(more));
    if (core_buf_overflow(&line)) return false;
    return secrets.ops->replace(secrets.ctx, core_str_from_cstr("credentials"), text, core_buf_len(&line), 0600) == PORTS_KFS_OK;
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
    ports_kfs_t data = hostsim_files(&j1_sim, HOSTSIM_PLACE_DATA);
    return data.ops->read_all(data.ctx, core_str_from_cstr("events.raw"), copy->bytes, sizeof copy->bytes, &copy->len) == PORTS_KFS_OK;
}

static uint32_t rows_read(void) {
    static unsigned char bytes[ROWS * TIMEROW_BYTES];
    posix_fs_t kept;
    uint32_t count = 0;
    size_t len = 0;
    if (posix_fs_open(&kept, &posix_fs_sys_libc, NULL, path_of_folder, FOLDER_MODE) != PORTS_KFS_OK) return 0;
    if (posix_fs_ops.read_all(&kept, core_str_from_cstr(TODAY), bytes, sizeof bytes, &len) != PORTS_KFS_OK) len = 0;
    if (len > 0 && posix_fs_ops.remove(&kept, core_str_from_cstr(TODAY)) != PORTS_KFS_OK) len = 0;
    posix_fs_close(&kept);
    if (rmdir(path_of_folder) != 0) return 0;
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
    CHECK_EQ_U64(test, rows_read(), 0);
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
    CHECK(test, ready(true));
    disk_full = true;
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
