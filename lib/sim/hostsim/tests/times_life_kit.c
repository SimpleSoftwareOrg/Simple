#define _POSIX_C_SOURCE 200809L
#include "lib/sim/hostsim/tests/times_life_kit.h"

#include <errno.h>
#include <fcntl.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <unistd.h>

#include "lib/drv/roottimes/roottimes.h"

static const char TODAY[] = "times-2027-01-15.rows";
static const int64_t MILLIS = 1000;
static const int64_t MICROS = 1000000;
static const int64_t NANOS = 1000;

times_fx_state times_fx;

static posix_clock_t clock_port;
static posix_fs_t files;
static posix_fs_sys_t folder_system;

static int64_t read_clock(void *context, int clock_id, int64_t *sec, int64_t *nsec) {
    const hostsim *sim = context;
    int64_t millis = clock_id == POSIX_CLOCK_REALTIME ? hostsim_wall_ms(sim) : (int64_t)hostsim_now(sim);
    int64_t micros;
    times_fx.micros_more += times_fx.micros_a_look;
    micros = millis * MILLIS + times_fx.micros_more;
    *sec = micros / MICROS;
    *nsec = micros % MICROS * NANOS;
    return 0;
}

static const posix_clock_sys_t CLOCK = {.gettime = read_clock};

static int64_t open_folder(void *context, const char *path) {
    int descriptor;
    (void)context;
    times_fx.folders_opened++;
    if (times_fx.folder == TIMES_FX_FOLDER_ABSENT) return -ENOENT;
    if (times_fx.folder == TIMES_FX_FOLDER_REFUSED || strcmp(path, "/srv/hostsim/times") != 0) return -EACCES;
    descriptor = open(times_fx.path_of_folder, O_RDONLY | O_DIRECTORY | O_CLOEXEC);
    return descriptor < 0 ? -EACCES : descriptor;
}

static int64_t make_folder(void *context, const char *path, unsigned mode) {
    (void)context;
    times_fx.folder_mode = mode;
    times_fx.folder = TIMES_FX_FOLDER_GIVEN;
    return strcmp(path, "/srv/hostsim/times") == 0 ? 0 : -EACCES;
}

static int64_t write_or_full(void *context, int descriptor, const void *bytes, size_t len) {
    ssize_t taken = times_fx.disk_full ? -1 : write(descriptor, bytes, len);
    (void)context;
    times_fx.folder_writes++;
    return taken < 0 ? -ENOSPC : taken;
}

static int64_t sync_counted(void *context, int descriptor) {
    (void)context;
    (void)descriptor;
    times_fx.folder_syncs++;
    return 0;
}

static bool folder_ready(void) {
    const char *directory = getenv("TMPDIR");
    int len = snprintf(times_fx.path_of_folder, sizeof times_fx.path_of_folder, "%s/times-XXXXXX", directory == NULL ? "/tmp" : directory);
    return len > 0 && len < TIMES_FX_PATH_BYTES && mkdtemp(times_fx.path_of_folder) != NULL;
}

bool times_fx_answered(uint32_t client) {
    core_str_t answer = hostsim_answer_of(&j1_sim, client);
    return core_str_find(answer, core_str_from_cstr("answered by system")) != CORE_NPOS;
}

static bool slice_read(void *program, core_str_t *digits) {
    uint32_t *left = program;
    if (times_fx.client_that_waits < HOSTSIM_CLIENTS && !times_fx_answered(times_fx.client_that_waits)) times_fx.slices_beside_a_call++;
    if (*left > 0) *left -= 1u;
    *digits = *left > 0 ? (core_str_t){NULL, 0} : core_str_from_cstr("0123456789ab");
    return *left == 0;
}

static void reset_times_fx(void) {
    times_fx.folder = TIMES_FX_FOLDER_GIVEN;
    times_fx.disk_full = false;
    times_fx.micros_a_look = 0;
    times_fx.micros_more = 0;
    times_fx.folders_opened = 0;
    times_fx.folder_mode = 0;
    times_fx.folder_writes = 0;
    times_fx.folder_syncs = 0;
    times_fx.slices_left = TIMES_FX_SLICES;
    times_fx.slices_beside_a_call = 0;
    times_fx.client_that_waits = HOSTSIM_CLIENTS;
}

bool times_fx_ready(bool wanted) {
    if (!j1_init() || !folder_ready() || !posix_clock_init(&clock_port, &CLOCK, &j1_sim)) return false;
    folder_system = posix_fs_sys_libc;
    folder_system.open_dir = open_folder;
    folder_system.mkdir = make_folder;
    folder_system.write = write_or_full;
    folder_system.fsync = sync_counted;
    j1_sim.world.times = (root_times_ports){.clock = &clock_port, .folder = &files, .system = &folder_system,
                                             .program = &times_fx.slices_left, .read_on = slice_read};
    j1_root.request_times = wanted;
    reset_times_fx();
    return true;
}

bool times_fx_running(void) {
    return hostsim_start(&j1_sim) == HOSTSIM_RUNNING && hostsim_settle(&j1_sim) == HOSTSIM_RUNNING;
}

bool times_fx_served(void) {
    uint32_t first;
    uint32_t second;
    if (!times_fx_running()) return false;
    first = j1_call("alpha", "service_reader");
    if (hostsim_settle(&j1_sim) != HOSTSIM_RUNNING) return false;
    second = j1_call("beta", "service_reader");
    if (hostsim_run_for(&j1_sim, TIMES_FX_AFTER_MS) != HOSTSIM_RUNNING) return false;
    return times_fx_answered(first) && times_fx_answered(second) && hostsim_stop(&j1_sim) == ROOT_EXIT_OK;
}

bool times_fx_call_then_wait(void) {
    uint32_t client = j1_call("alpha", "service_reader");
    times_fx.client_that_waits = client;
    return hostsim_run_for(&j1_sim, TIMES_FX_AFTER_MS) == HOSTSIM_RUNNING && times_fx_answered(client);
}

bool times_fx_answered_and_no_room(void) {
    uint32_t client;
    if (!times_fx_ready(true) || !times_fx_running()) return false;
    client = j1_call("alpha", "service_reader");
    if (hostsim_settle(&j1_sim) != HOSTSIM_RUNNING || !times_fx_answered(client)) return false;
    hostsim_room(&j1_sim, j1_sim.memory.push_mark - 1u);
    return hostsim_run_for(&j1_sim, 2 * TIMES_FX_AFTER_MS) == HOSTSIM_RUNNING;
}

static bool row_kept(const unsigned char *bytes, uint32_t *count) {
    if (timerow_read(bytes, &times_fx.rows[*count])) {
        *count += 1u;
        return true;
    }
    if (times_fx.lives_read == TIMES_FX_LIVES || !timelife_read(bytes, &times_fx.lives[times_fx.lives_read])) return false;
    times_fx.lives_read++;
    return true;
}

uint32_t times_fx_rows_read(void) {
    static unsigned char bytes[TIMES_FX_ROWS * TIMEROW_BYTES];
    posix_fs_t kept;
    uint32_t count = 0;
    size_t place = 0;
    size_t len = 0;
    times_fx.lives_read = 0;
    if (posix_fs_open(&kept, &posix_fs_sys_libc, NULL, (posix_fs_dir_t){times_fx.path_of_folder, TIMES_FX_FOLDER_MODE}) != PORTS_KFS_OK) return 0;
    if (posix_fs_ops.read_all(&kept, core_str_from_cstr(TODAY), (ports_room_t){bytes, sizeof bytes}, &len) != PORTS_KFS_OK) len = 0;
    if (len > 0 && posix_fs_ops.remove(&kept, core_str_from_cstr(TODAY)) != PORTS_KFS_OK) len = 0;
    posix_fs_close(&kept);
    if (rmdir(times_fx.path_of_folder) != 0) return 0;
    while (place < len && row_kept(bytes + place, &count)) place += TIMEROW_BYTES;
    return place == len ? count : 0;
}

void times_fx_end(void) {
    const root_crew crew = {.world = &j1_sim.world, .memory = &j1_sim.memory, .program = "hostsim"};
    root_times_end(&crew);
}

void times_fx_stopped_in_order(void) {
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

bool times_fx_served_and_stopped(bool from_a_file, size_t *bytes) {
    const simfs_read read = {.bytes = bytes};
    if (!times_fx_ready(true)) return false;
    if (from_a_file) named_by_its_file();
    if (!times_fx_running() || !times_fx_call_then_wait()) return false;
    if (simfs_read_all(&j1_sim.data_fs, core_str_from_cstr("events.raw"), &read) != PORTS_KFS_E_TOO_BIG) return false;
    times_fx_stopped_in_order();
    return true;
}
