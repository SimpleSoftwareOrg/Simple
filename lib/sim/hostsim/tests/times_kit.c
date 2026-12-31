#define _POSIX_C_SOURCE 200809L
#include "lib/sim/hostsim/tests/times_kit.h"

#include <errno.h>
#include <fcntl.h>
#include <stdio.h>
#include <stdlib.h>
#include <unistd.h>

enum { KIT_PATH_BYTES = 512, KIT_NAMES = 8, KIT_FOLDER_MODE = 0700 };

static const int64_t MILLIS = 1000;
static const int64_t MICROS = 1000000;
static const int64_t NANOS = 1000;

int64_t times_kit_micros_a_look;

static int64_t micros_more;
static char folder_path[KIT_PATH_BYTES];
static posix_clock_t clock;
static posix_fs_t files;
static posix_fs_sys_t folder_system;
static ports_kfs_dirent_t names[KIT_NAMES];

static int64_t read_clock(void *context, int clock_id, int64_t *sec, int64_t *nsec) {
    const hostsim *sim = context;
    const int64_t millis = clock_id == POSIX_CLOCK_REALTIME ? hostsim_wall_ms(sim) : (int64_t)hostsim_now(sim);
    int64_t micros;
    micros_more += times_kit_micros_a_look;
    micros = millis * MILLIS + micros_more;
    *sec = micros / MICROS;
    *nsec = micros % MICROS * NANOS;
    return 0;
}

static char kit_program[] = "0123456789ab";

static const posix_clock_sys_t CLOCK = {.gettime = read_clock};

static bool read_program(void *program, core_str_t *digits) {
    *digits = core_str_from_cstr(program);
    return true;
}

static int64_t open_folder(void *context, const char *path) {
    int descriptor;
    (void)context;
    (void)path;
    descriptor = open(folder_path, O_RDONLY | O_DIRECTORY | O_CLOEXEC);
    return descriptor < 0 ? -EACCES : descriptor;
}

bool times_kit_ready(hostsim *sim) {
    const char *directory = getenv("TMPDIR");
    const int len = snprintf(folder_path, sizeof folder_path, "%s/times-kit-XXXXXX", directory == NULL ? "/tmp" : directory);
    if (len <= 0 || len >= KIT_PATH_BYTES || mkdtemp(folder_path) == NULL || !posix_clock_init(&clock, &CLOCK, sim)) return false;
    folder_system = posix_fs_sys_libc;
    folder_system.open_dir = open_folder;
    sim->world.times = (root_times_ports){.clock = &clock, .folder = &files, .system = &folder_system,
                                          .program = kit_program, .read_on = read_program};
    times_kit_micros_a_look = 0;
    micros_more = 0;
    return true;
}

bool times_kit_unreadable(const char *name) {
    const int folder = open(folder_path, O_RDONLY | O_DIRECTORY | O_CLOEXEC);
    const bool made = folder >= 0 && symlinkat(name, folder, name) == 0;
    return folder >= 0 && close(folder) == 0 && made;
}

bool times_kit_end(void) {
    uint32_t count = 0;
    bool more = false;
    posix_fs_t kept;
    if (posix_fs_open(&kept, &posix_fs_sys_libc, NULL, (posix_fs_dir_t){folder_path, KIT_FOLDER_MODE}) != PORTS_KFS_OK) return false;
    if (posix_fs_ops.list(&kept, (core_str_t){NULL, 0}, (ports_kfs_page_t){names, KIT_NAMES, &count, &more}) != PORTS_KFS_OK) count = 0;
    for (uint32_t index = 0; index < count; index++) {
        if (posix_fs_ops.remove(&kept, core_str_from_cstr(names[index].name)) != PORTS_KFS_OK) more = true;
    }
    posix_fs_close(&kept);
    return !more && rmdir(folder_path) == 0;
}
