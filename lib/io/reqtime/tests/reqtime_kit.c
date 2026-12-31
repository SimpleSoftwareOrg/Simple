#define _POSIX_C_SOURCE 200809L
#include "lib/io/reqtime/tests/reqtime_kit.h"

#include <errno.h>
#include <fcntl.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/stat.h>
#include <unistd.h>

enum { KIT_PATH_BYTES = 512, KIT_FILES = 96, KIT_BEGINS_US = 5000000, KIT_FOLDER_MODE = 0700 };

static const int64_t MICROS = 1000000;
static const int64_t NANOS = 1000;
static const int64_t DAY_S = 86400;

reqtime reqtime_kit_times;
reqtime_line *reqtime_kit_line;
posix_fs_t reqtime_kit_folder;
bool reqtime_kit_disk_full;

static posix_clock_t kit_clock;
static int64_t kit_now_us;
static int64_t kit_days_s;
static int64_t kit_back_us;
static char kit_path[KIT_PATH_BYTES];
static posix_fs_sys_t kit_system;
static ports_kfs_dirent_t kit_entries[KIT_FILES];

static int64_t read_clock(void *context, int clock_id, int64_t *sec, int64_t *nsec) {
    (void)context;
    int64_t now = kit_now_us - (clock_id == POSIX_CLOCK_REALTIME ? kit_back_us : 0);
    *sec = now / MICROS + (clock_id == POSIX_CLOCK_REALTIME ? REQTIME_KIT_WALL_S + kit_days_s : 0);
    *nsec = now % MICROS * NANOS;
    return 0;
}

static const posix_clock_sys_t KIT_CLOCK = {.gettime = read_clock};

static int64_t write_or_full(void *context, int descriptor, const void *bytes, size_t len) {
    ssize_t taken = reqtime_kit_disk_full ? -1 : write(descriptor, bytes, len);
    (void)context;
    return taken < 0 ? -ENOSPC : taken;
}

void reqtime_kit_pass(uint32_t micros) { kit_now_us += micros; }

void reqtime_kit_day(void) { kit_days_s += DAY_S; }

void reqtime_kit_wall_back(uint32_t micros) { kit_back_us += micros; }

bool reqtime_kit_limits(uint64_t day_bytes, uint64_t folder_bytes) {
    const reqtime_config config = {.clock = &kit_clock, .files = &reqtime_kit_folder,
                                   .limits = {.day_bytes = day_bytes, .folder_bytes = folder_bytes}};
    return reqtime_init(&reqtime_kit_times, &config);
}

static bool folder_ready(void) {
    const char *directory = getenv("TMPDIR");
    int len = snprintf(kit_path, sizeof kit_path, "%s/reqtime-XXXXXX", directory == NULL ? "/tmp" : directory);
    if (len < 0 || len >= KIT_PATH_BYTES || mkdtemp(kit_path) == NULL) return false;
    kit_system = posix_fs_sys_libc;
    kit_system.write = write_or_full;
    return posix_fs_open(&reqtime_kit_folder, &kit_system, NULL, (posix_fs_dir_t){kit_path, KIT_FOLDER_MODE}) == PORTS_KFS_OK;
}

bool reqtime_kit_start(timerow_kind kind) {
    kit_now_us = KIT_BEGINS_US;
    kit_days_s = 0;
    kit_back_us = 0;
    reqtime_kit_disk_full = false;
    if (!folder_ready() || !posix_clock_init(&kit_clock, &KIT_CLOCK, NULL)) return false;
    if (!reqtime_kit_limits(REQTIME_DAY_BYTES, REQTIME_FOLDER_BYTES)) return false;
    reqtime_kit_line = reqtime_listen(&reqtime_kit_times, kind);
    return reqtime_kit_line != NULL;
}

bool reqtime_kit_subfolder(const char *name) { return mkdirat(reqtime_kit_folder.dir_fd, name, KIT_FOLDER_MODE) == 0; }

bool reqtime_kit_unreadable(const char *name) { return symlinkat(name, reqtime_kit_folder.dir_fd, name) == 0; }

static uint32_t list_entries(bool *listed) {
    uint32_t count = 0;
    bool more = false;
    ports_kfs_err_t result = posix_fs_ops.list(&reqtime_kit_folder, (core_str_t){NULL, 0}, (ports_kfs_page_t){kit_entries, KIT_FILES, &count, &more});
    if (listed != NULL) *listed = result == PORTS_KFS_OK && !more;
    return result == PORTS_KFS_OK ? count : 0;
}

uint32_t reqtime_kit_count(void) {
    return list_entries(NULL);
}

bool reqtime_kit_end(void) {
    bool removed = true;
    uint32_t count = list_entries(&removed);
    for (uint32_t index = 0; index < count; index++) {
        const char *name = kit_entries[index].name;
        if (unlinkat(reqtime_kit_folder.dir_fd, name, 0) != 0 && unlinkat(reqtime_kit_folder.dir_fd, name, AT_REMOVEDIR) != 0) {
            removed = false;
        }
    }
    posix_fs_close(&reqtime_kit_folder);
    return rmdir(kit_path) == 0 && removed;
}

void reqtime_kit_take(uint32_t conn, const char *bytes) { reqtime_taken(reqtime_kit_line, conn, core_str_from_cstr(bytes)); }

void reqtime_kit_send(uint32_t conn, const char *bytes) {
    reqtime_sending(reqtime_kit_line, conn, core_str_from_cstr(bytes));
    reqtime_sent(reqtime_kit_line, conn, core_str_from_cstr(bytes));
}

const timerow *reqtime_kit_close(uint32_t conn) {
    uint32_t held = reqtime_kit_times.store.held;
    reqtime_closing(reqtime_kit_line, conn);
    return reqtime_kit_times.store.held == held + 1u ? &reqtime_kit_times.store.rows[held] : NULL;
}

void reqtime_kit_row(void) {
    reqtime_turn_begin(&reqtime_kit_times);
    reqtime_kit_pass(REQTIME_SLOW_TURN_US + 1);
    reqtime_turn_part(&reqtime_kit_times, 0);
    reqtime_turn_end(&reqtime_kit_times, core_str_from_cstr("run"));
}

uint64_t reqtime_kit_size(const char *name) {
    uint32_t count = reqtime_kit_count();
    for (uint32_t index = 0; index < count; index++) {
        if (strcmp(kit_entries[index].name, name) == 0) return kit_entries[index].size;
    }
    return 0;
}
