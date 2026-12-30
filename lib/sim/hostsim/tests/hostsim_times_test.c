#define _POSIX_C_SOURCE 200809L
#include <errno.h>
#include <fcntl.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <unistd.h>

#include "ctest/ctest.h"
#include "lib/drv/roottimes/roottimes.h"
#include "lib/io/reqtime/row/timelife.h"
#include "lib/io/reqtime/row/timerow.h"
#include "lib/sim/hostsim/tests/j1.h"

enum { PATH_BYTES = 512, EVENT_BYTES = 8388608, ROWS = 512, LIVES = 8, FOLDER_MODE = 0700, AFTER_MS = 11000, SLICES = 40, SLICES_NEVER = 1000 };
enum { CALLS = 5, BETWEEN_CALLS_MS = 200, PATIENCE_MS = 30000, HOURS_THREE_MS = 10800000 };

typedef enum { FOLDER_GIVEN = 0, FOLDER_REFUSED, FOLDER_ABSENT } folder_kind;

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
static uint32_t folder_mode;
static uint32_t folder_writes;
static uint32_t folder_syncs;
static char path_of_folder[PATH_BYTES];
static posix_clock_t clock;
static posix_fs_t files;
static posix_fs_sys_t folder_system;
static events_copy without_times;
static events_copy with_times;
static timerow rows[ROWS];
static timelife lives[LIVES];
static uint32_t lives_read;
static uint32_t slices_left;
static uint32_t slices_beside_a_call;
static uint32_t client_that_waits;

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
    if (folder == FOLDER_ABSENT) return -ENOENT;
    if (folder == FOLDER_REFUSED || strcmp(path, "/srv/hostsim/times") != 0) return -EACCES;
    descriptor = open(path_of_folder, O_RDONLY | O_DIRECTORY | O_CLOEXEC);
    return descriptor < 0 ? -EACCES : descriptor;
}

static int64_t make_folder(void *context, const char *path, unsigned mode) {
    (void)context;
    folder_mode = mode;
    folder = FOLDER_GIVEN;
    return strcmp(path, "/srv/hostsim/times") == 0 ? 0 : -EACCES;
}

static int64_t write_or_full(void *context, int descriptor, const void *bytes, size_t len) {
    ssize_t taken = disk_full ? -1 : write(descriptor, bytes, len);
    (void)context;
    folder_writes++;
    return taken < 0 ? -ENOSPC : taken;
}

static int64_t sync_counted(void *context, int descriptor) {
    (void)context;
    (void)descriptor;
    folder_syncs++;
    return 0;
}

static bool folder_ready(void) {
    const char *directory = getenv("TMPDIR");
    int len = snprintf(path_of_folder, sizeof path_of_folder, "%s/times-XXXXXX", directory == NULL ? "/tmp" : directory);
    return len > 0 && len < PATH_BYTES && mkdtemp(path_of_folder) != NULL;
}

static bool answered(uint32_t client) {
    core_str_t answer = hostsim_answer_of(&j1_sim, client);
    return core_str_find(answer, core_str_from_cstr("answered by system")) != CORE_NPOS;
}

static bool slice_read(void *program, core_str_t *digits) {
    uint32_t *left = program;
    if (client_that_waits < HOSTSIM_CLIENTS && !answered(client_that_waits)) slices_beside_a_call++;
    if (*left > 0) *left -= 1u;
    *digits = *left > 0 ? (core_str_t){NULL, 0} : core_str_from_cstr("0123456789ab");
    return *left == 0;
}

static bool ready(bool wanted) {
    if (!j1_init() || !folder_ready() || !posix_clock_init(&clock, &CLOCK, &j1_sim)) return false;
    folder_system = posix_fs_sys_libc;
    folder_system.open_dir = open_folder;
    folder_system.mkdir = make_folder;
    folder_system.write = write_or_full;
    folder_system.fsync = sync_counted;
    j1_sim.world.times = (root_times_ports){.clock = &clock, .folder = &files, .system = &folder_system,
                                             .program = &slices_left, .read_on = slice_read};
    j1_root.request_times = wanted;
    folder = FOLDER_GIVEN;
    disk_full = false;
    micros_a_look = 0;
    micros_more = 0;
    folders_opened = 0;
    folder_mode = 0;
    folder_writes = 0;
    folder_syncs = 0;
    slices_left = SLICES;
    slices_beside_a_call = 0;
    client_that_waits = HOSTSIM_CLIENTS;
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

static bool row_kept(const unsigned char *bytes, uint32_t *count) {
    if (timerow_read(bytes, &rows[*count])) {
        *count += 1u;
        return true;
    }
    if (lives_read == LIVES || !timelife_read(bytes, &lives[lives_read])) return false;
    lives_read++;
    return true;
}

static uint32_t rows_read(void) {
    static unsigned char bytes[ROWS * TIMEROW_BYTES];
    posix_fs_t kept;
    uint32_t count = 0;
    size_t place = 0;
    size_t len = 0;
    lives_read = 0;
    if (posix_fs_open(&kept, &posix_fs_sys_libc, NULL, (posix_fs_dir_t){path_of_folder, FOLDER_MODE}) != PORTS_KFS_OK) return 0;
    if (posix_fs_ops.read_all(&kept, core_str_from_cstr(TODAY), bytes, sizeof bytes, &len) != PORTS_KFS_OK) len = 0;
    if (len > 0 && posix_fs_ops.remove(&kept, core_str_from_cstr(TODAY)) != PORTS_KFS_OK) len = 0;
    posix_fs_close(&kept);
    if (rmdir(path_of_folder) != 0) return 0;
    while (place < len && row_kept(bytes + place, &count)) place += TIMEROW_BYTES;
    return place == len ? count : 0;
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
    CHECK_EQ_U64(test, folder_syncs, 0);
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
        if (rows[index].kind == TIMEROW_TURN) slow = &rows[index];
    }
    return slow;
}

static const timerow *last_with_a_call(uint32_t count) {
    const timerow *outside = NULL;
    for (uint32_t index = 0; index < count; index++) {
        if (rows[index].calls > 0) outside = &rows[index];
    }
    return outside;
}

static void t_a_slow_program_tells_its_long_turns(ctest_t *test) {
    const timerow *slow;
    const timerow *outside;
    uint32_t count;
    CHECK(test, ready(true));
    micros_a_look = 40000;
    CHECK(test, served());
    count = rows_read();
    slow = last_slow_turn(count);
    outside = last_with_a_call(count);
    CHECK(test, slow != NULL && slow->name_bytes > 0 && slow->longest_us > 0);
    CHECK(test, outside != NULL && outside->outside_us >= (uint32_t)micros_a_look);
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

static bool call_then_wait(void) {
    uint32_t client = j1_call("alpha", "service_reader");
    client_that_waits = client;
    return hostsim_run_for(&j1_sim, AFTER_MS) == HOSTSIM_RUNNING && answered(client);
}

static bool running(void) { return hostsim_start(&j1_sim) == HOSTSIM_RUNNING && hostsim_settle(&j1_sim) == HOSTSIM_RUNNING; }

static void t_every_time_it_stops_working_is_told_once(ctest_t *test) {
    static const char LINE[] = "request times are not kept: the file cannot be written";
    CHECK(test, ready(true) && running());
    disk_full = true;
    CHECK(test, call_then_wait() && call_then_wait());
    CHECK(test, folder_writes >= 2);
    CHECK_EQ_U64(test, hostsim_said(&j1_sim, LINE), 1);
    disk_full = false;
    CHECK(test, call_then_wait());
    disk_full = true;
    CHECK(test, call_then_wait() && call_then_wait());
    CHECK_EQ_U64(test, hostsim_said(&j1_sim, LINE), 2);
    CHECK_EQ_I64(test, hostsim_stop(&j1_sim), ROOT_EXIT_OK);
    CHECK_EQ_U64(test, rows_read(), 1);
}

static bool answered_and_no_room(void) {
    uint32_t client;
    if (!ready(true) || !running()) return false;
    client = j1_call("alpha", "service_reader");
    if (hostsim_settle(&j1_sim) != HOSTSIM_RUNNING || !answered(client)) return false;
    hostsim_room(&j1_sim, j1_sim.memory.push_mark - 1u);
    return hostsim_run_for(&j1_sim, 2 * AFTER_MS) == HOSTSIM_RUNNING;
}

static void t_nothing_is_written_while_the_disk_is_short_of_space(ctest_t *test) {
    CHECK(test, answered_and_no_room());
    CHECK_EQ_U64(test, folder_writes, 0);
    hostsim_room_back(&j1_sim);
    CHECK_EQ_I64(test, hostsim_run_for(&j1_sim, AFTER_MS), HOSTSIM_RUNNING);
    CHECK_EQ_U64(test, folder_writes, 1);
    CHECK_EQ_I64(test, hostsim_stop(&j1_sim), ROOT_EXIT_OK);
    CHECK_EQ_U64(test, rows_read(), 1);
}

static void times_end(void) {
    const root_crew crew = {.world = &j1_sim.world, .memory = &j1_sim.memory, .program = "hostsim"};
    root_times_end(&crew);
}

static void stopped_in_order(void) {
    const root_crew crew = {.world = &j1_sim.world, .memory = &j1_sim.memory, .program = "hostsim"};
    root_times_stopping(&crew);
    root_times_end(&crew);
    root_times_stopping(&crew);
}

static void named_by_its_file(void) {
    static const uint8_t digest[] = {0xfe, 0xdc, 0xba, 0x98, 0x76, 0x54};
    static evhost_code codes[EV_MAX_SYSTEMS];
    static evhost_config hosting;
    hosting = *j1_root.host;
    hosting.codes = codes;
    hosting.code_count = hosting.application->system_count;
    for (uint16_t system = 0; system < hosting.code_count; system++) {
        codes[system] = (evhost_code){.form = EV_VERSION_SHARED_OBJECT};
        memcpy(codes[system].digest, digest, sizeof digest);
    }
    j1_root.host = &hosting;
}

static bool served_and_stopped(bool from_a_file, size_t *bytes) {
    ports_kfs_t data;
    if (!ready(true)) return false;
    if (from_a_file) named_by_its_file();
    if (!running() || !call_then_wait()) return false;
    data = hostsim_files(&j1_sim, HOSTSIM_PLACE_DATA);
    if (data.ops->read_all(data.ctx, core_str_from_cstr("events.raw"), NULL, 0, bytes) != PORTS_KFS_E_TOO_BIG) return false;
    stopped_in_order();
    return true;
}

static void t_a_program_says_when_it_serves_and_when_it_stops(ctest_t *test) {
    size_t bytes = 0;
    CHECK(test, served_and_stopped(false, &bytes));
    CHECK_EQ_U64(test, rows_read(), 1);
    CHECK_EQ_U64(test, lives_read, 3);
    CHECK(test, lives[0].kind == TIMELIFE_START && lives[1].kind == TIMELIFE_VERSION && lives[2].kind == TIMELIFE_STOP);
    CHECK(test, lives[0].log_bytes > 0 && lives[0].log_bytes < bytes);
    CHECK_EQ_U64(test, lives[2].log_bytes, bytes);
    CHECK(test, lives[0].began_us <= rows[0].began_us && lives[2].began_us > rows[0].began_us);
}

static uint32_t sizes_at_the_hour(void) {
    static const int64_t HOUR_US = 3600000000;
    static const int64_t LATE_US = 120000000;
    uint32_t count = 0;
    for (uint32_t index = 0; index < lives_read; index++) {
        if (lives[index].kind == TIMELIFE_SIZE && lives[index].log_bytes > 0 && lives[index].began_us % HOUR_US < LATE_US) count++;
    }
    return count;
}

static void t_a_running_program_writes_the_size_of_the_file_once_an_hour(ctest_t *test) {
    CHECK(test, ready(true) && running());
    CHECK_EQ_I64(test, hostsim_run_for(&j1_sim, HOURS_THREE_MS), HOSTSIM_RUNNING);
    stopped_in_order();
    CHECK_EQ_U64(test, rows_read(), 0);
    CHECK_EQ_U64(test, lives_read, 6);
    CHECK_EQ_U64(test, sizes_at_the_hour(), 3);
}

static void t_the_version_follows_the_start_and_no_call_waits_for_it(ctest_t *test) {
    CHECK(test, ready(true) && hostsim_start(&j1_sim) == HOSTSIM_RUNNING && slices_left > 1);
    client_that_waits = j1_call("alpha", "service_reader");
    CHECK(test, hostsim_settle(&j1_sim) == HOSTSIM_RUNNING && answered(client_that_waits));
    stopped_in_order();
    CHECK_EQ_U64(test, rows_read(), 1);
    CHECK_EQ_U64(test, lives_read, 3);
    CHECK_EQ_U64(test, timelife_text(lives[0].host).len, 0);
    CHECK(test, core_str_eq(timelife_text(lives[1].host), core_str_from_cstr("0123456789ab")));
    CHECK(test, core_str_eq(timelife_text(lives[2].application), core_str_from_cstr("0123456789ab")));
    CHECK_EQ_U64(test, slices_left, 0);
    CHECK_EQ_U64(test, slices_beside_a_call, 0);
}

static void t_an_open_connection_does_not_keep_the_version_away(ctest_t *test) {
    uint32_t idle;
    CHECK(test, ready(true) && hostsim_start(&j1_sim) == HOSTSIM_RUNNING);
    idle = hostsim_client_at(&j1_sim, hostsim_now(&j1_sim), NULL, 0);
    slices_left = SLICES;
    for (uint32_t call = 0; call < CALLS; call++) {
        const uint32_t client = j1_call("alpha", "service_reader");
        CHECK(test, client < HOSTSIM_CLIENTS && hostsim_run_for(&j1_sim, BETWEEN_CALLS_MS) == HOSTSIM_RUNNING && answered(client));
    }
    CHECK(test, idle > 0 && !hostsim_settled(&j1_sim, idle) && j1_sim.memory.times.calls->conns[0].used);
    CHECK_EQ_U64(test, slices_left, 0);
    times_end();
    CHECK_EQ_U64(test, rows_read(), CALLS);
}

static void t_after_30_seconds_the_version_waits_for_nobody(ctest_t *test) {
    const uint32_t held = REQTIME_CONNS - 1;
    uint32_t before;
    CHECK(test, ready(true) && hostsim_start(&j1_sim) == HOSTSIM_RUNNING);
    reqtime_accepted(j1_sim.memory.times.calls, held);
    reqtime_taken(j1_sim.memory.times.calls, held, core_str_from_cstr("POST /mcp"));
    before = slices_left;
    CHECK(test, hostsim_run_for(&j1_sim, PATIENCE_MS - AFTER_MS) == HOSTSIM_RUNNING);
    CHECK(test, before > 0 && slices_left == before);
    CHECK(test, hostsim_run_for(&j1_sim, AFTER_MS + AFTER_MS) == HOSTSIM_RUNNING);
    CHECK_EQ_U64(test, slices_left, 0);
    times_end();
    CHECK(test, rows_read() == 0 && lives_read == 2 && lives[1].kind == TIMELIFE_VERSION);
}

static void t_an_application_from_a_file_is_named_apart_from_its_program(ctest_t *test) {
    size_t bytes = 0;
    CHECK(test, served_and_stopped(true, &bytes));
    CHECK_EQ_U64(test, rows_read(), 1);
    CHECK_EQ_U64(test, lives_read, 3);
    CHECK_EQ_U64(test, timelife_text(lives[0].host).len, 0);
    for (size_t index = 0; index < 3; index++) {
        CHECK(test, index == 0 || core_str_eq(timelife_text(lives[index].host), core_str_from_cstr("0123456789ab")));
        CHECK(test, core_str_eq(timelife_text(lives[index].application), core_str_from_cstr("fedcba987654")));
    }
}

static void t_nothing_is_written_at_the_end_without_space(ctest_t *test) {
    CHECK(test, answered_and_no_room());
    times_end();
    CHECK_EQ_U64(test, folder_writes, 0);
    CHECK_EQ_U64(test, rows_read(), 0);
}

static void t_a_program_that_ends_early_leaves_its_start(ctest_t *test) {
    CHECK(test, ready(true));
    slices_left = SLICES_NEVER;
    CHECK_EQ_I64(test, hostsim_start(&j1_sim), HOSTSIM_RUNNING);
    times_end();
    CHECK_EQ_U64(test, rows_read(), 0);
    CHECK_EQ_U64(test, lives_read, 1);
    CHECK(test, lives[0].kind == TIMELIFE_START && timelife_text(lives[0].host).len == 0);
}

static void t_the_end_writes_what_is_held(ctest_t *test) {
    CHECK(test, ready(true) && running());
    CHECK(test, j1_call("alpha", "service_reader") < HOSTSIM_CLIENTS);
    CHECK_EQ_I64(test, hostsim_settle(&j1_sim), HOSTSIM_RUNNING);
    CHECK_EQ_U64(test, folder_writes, 0);
    times_end();
    times_end();
    CHECK_EQ_U64(test, folder_writes, 1);
    CHECK_EQ_U64(test, rows_read(), 1);
    CHECK_EQ_U64(test, lives_read, 2);
}

static void t_a_new_folder_is_for_the_program_alone(ctest_t *test) {
    CHECK(test, ready(true));
    folder = FOLDER_ABSENT;
    CHECK(test, served());
    CHECK_EQ_U64(test, folder_mode, 0700);
    CHECK_EQ_U64(test, folders_opened, 2);
    CHECK_EQ_U64(test, rows_read(), 2);
}

static void t_one_line_of_the_settings_switches_them_off(ctest_t *test) {
    CHECK(test, ready(true) && settings_more("REQUEST_TIMES=off\n"));
    CHECK(test, served());
    CHECK_EQ_U64(test, folders_opened, 0);
    CHECK_EQ_U64(test, rows_read(), 0);
}

CTEST_SUITE("hostsim_times",
            {"a_running_program_writes_the_size_of_the_file_once_an_hour", t_a_running_program_writes_the_size_of_the_file_once_an_hour},
            {"the_event_file_is_the_same_with_and_without_times", t_the_event_file_is_the_same_with_and_without_times},
            {"every_call_leaves_one_row_with_its_name", t_every_call_leaves_one_row_with_its_name},
            {"a_program_says_when_it_serves_and_when_it_stops", t_a_program_says_when_it_serves_and_when_it_stops},
            {"an_application_from_a_file_is_named_apart_from_its_program", t_an_application_from_a_file_is_named_apart_from_its_program},
            {"the_version_follows_the_start_and_no_call_waits_for_it", t_the_version_follows_the_start_and_no_call_waits_for_it},
            {"a_slow_program_tells_its_long_turns", t_a_slow_program_tells_its_long_turns},
            {"a_refused_folder_stops_nothing", t_a_refused_folder_stops_nothing},
            {"a_full_disk_stops_nothing_and_is_told_once", t_a_full_disk_stops_nothing_and_is_told_once},
            {"every_time_it_stops_working_is_told_once", t_every_time_it_stops_working_is_told_once},
            {"nothing_is_written_while_the_disk_is_short_of_space", t_nothing_is_written_while_the_disk_is_short_of_space},
            {"nothing_is_written_at_the_end_without_space", t_nothing_is_written_at_the_end_without_space},
            {"an_open_connection_does_not_keep_the_version_away", t_an_open_connection_does_not_keep_the_version_away},
            {"after_30_seconds_the_version_waits_for_nobody", t_after_30_seconds_the_version_waits_for_nobody},
            {"a_program_that_ends_early_leaves_its_start", t_a_program_that_ends_early_leaves_its_start},
            {"the_end_writes_what_is_held", t_the_end_writes_what_is_held},
            {"a_new_folder_is_for_the_program_alone", t_a_new_folder_is_for_the_program_alone},
            {"one_line_of_the_settings_switches_them_off", t_one_line_of_the_settings_switches_them_off})
