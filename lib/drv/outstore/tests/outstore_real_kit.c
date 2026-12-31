#include "lib/drv/outstore/tests/outstore_real_kit.h"

#include <dirent.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <unistd.h>

enum {
    FOLDER_MODE = 0700,
    PATH_BYTES = 1024,
    START_S = 1785600000
};

static char base_folder[OUTSTORE_REAL_FOLDER_BYTES];
static char sub_folders[3][OUTSTORE_REAL_FOLDER_BYTES];
static char scratch_path[PATH_BYTES];
static posix_fs_sys_t quick_sys;

static int64_t no_sync(void *context, int descriptor) {
    (void)context;
    (void)descriptor;
    return 0;
}

const char *outstore_real_folder(uint32_t kind) {
    return sub_folders[kind];
}

static bool make_dir(const char *path) {
    posix_fs_t made;
    if (posix_fs_open(&made, &quick_sys, NULL, (posix_fs_dir_t){path, FOLDER_MODE}) != PORTS_KFS_OK) return false;
    posix_fs_close(&made);
    return true;
}

bool outstore_real_begin(const char *tag) {
    const char *env = getenv("TMPDIR");
    const char *root = env == NULL || env[0] == '\0' ? "." : env;
    const char *names[] = {"mem", "disk", "idx"};
    quick_sys = posix_fs_sys_libc;
    quick_sys.fsync = no_sync;
    const int32_t len = snprintf(base_folder, sizeof base_folder, "%s/outstore-%s-%ld", root, tag, (long)getpid());
    if (len <= 0 || len >= OUTSTORE_REAL_FOLDER_BYTES || !make_dir(base_folder)) return false;
    for (uint32_t spot = 0; spot < 3u; spot++) {
        const int32_t sub = snprintf(sub_folders[spot], sizeof sub_folders[spot], "%s/%s", base_folder, names[spot]);
        if (sub <= 0 || sub >= OUTSTORE_REAL_FOLDER_BYTES || !make_dir(sub_folders[spot])) return false;
    }
    return true;
}

static bool remove_dir_contents(const char *folder) {
    DIR *listing = opendir(folder);
    if (listing == NULL) return false;
    for (const struct dirent *entry = readdir(listing); entry != NULL; entry = readdir(listing)) {
        if (strcmp(entry->d_name, ".") == 0 || strcmp(entry->d_name, "..") == 0) continue;
        (void)snprintf(scratch_path, sizeof scratch_path, "%s/%s", folder, entry->d_name);
        (void)unlink(scratch_path);
    }
    return closedir(listing) == 0 && rmdir(folder) == 0;
}

bool outstore_real_end(void) {
    bool good = true;
    for (uint32_t spot = 0; spot < 3u; spot++) good = remove_dir_contents(sub_folders[spot]) && good;
    return rmdir(base_folder) == 0 && good;
}

static bool open_common(outstore_real *real) {
    bool good = posix_clock_init_real(&real->clock);
    for (size_t spot = 0; spot < OUTSTORE_REAL_LOCKS; spot++) good = pflock_init_real(&real->locks[spot]) && good;
    if (!good) return false;
    if (posix_fs_open(&real->disk, &quick_sys, NULL, (posix_fs_dir_t){sub_folders[1], FOLDER_MODE}) != PORTS_KFS_OK) return false;
    if (posix_fs_open(&real->index_files, &quick_sys, NULL, (posix_fs_dir_t){sub_folders[2], FOLDER_MODE}) != PORTS_KFS_OK) return false;
    const outindex_ports ports = {
        .files = posix_fs_port(&real->index_files),
        .clock = posix_clock_port(&real->clock),
        .folder = core_str_from_cstr(sub_folders[2]),
        .file_lock = pflock_port(&real->locks[0]),
        .slot_lock = pflock_port(&real->locks[1]),
        .pins_lock = pflock_port(&real->locks[2]),
        .probe_lock = pflock_port(&real->locks[3]),
    };
    return outindex_open(&real->index, &ports) == OUTINDEX_OK;
}

static const outstore_opener_ops real_opener_ops = {outstore_open_real};

static bool finish_store(outstore_real *real, uint64_t memory_limit, uint64_t disk_limit) {
    real->folders.paths[OUTBOOK_MEMORY] = core_str_from_cstr(sub_folders[0]);
    real->folders.paths[OUTBOOK_DISK] = core_str_from_cstr(sub_folders[1]);
    const outstore_config config = {
        .folders = {posix_fs_port(&real->memory), posix_fs_port(&real->disk)},
        .opener = {&real->folders, &real_opener_ops},
        .index = &real->index,
        .limits = {memory_limit, disk_limit},
        .start_s = START_S,
        .room = real->room,
        .room_bytes = sizeof real->room,
    };
    return outstore_init(&real->store, &config);
}

bool outstore_real_open(outstore_real *real, uint64_t memory_limit, uint64_t disk_limit) {
    if (posix_fs_open(&real->memory, &quick_sys, NULL, (posix_fs_dir_t){sub_folders[0], FOLDER_MODE}) != PORTS_KFS_OK) return false;
    return open_common(real) && finish_store(real, memory_limit, disk_limit);
}

bool outstore_real_open_sys(outstore_real *real, const posix_fs_sys_t *memory_sys, void *memory_ctx) {
    if (posix_fs_open(&real->memory, memory_sys, memory_ctx, (posix_fs_dir_t){sub_folders[0], FOLDER_MODE}) != PORTS_KFS_OK) return false;
    return open_common(real) && finish_store(real, 1048576u, 1048576u);
}

void outstore_real_close(outstore_real *real) {
    outindex_close(&real->index);
    posix_fs_close(&real->memory);
    posix_fs_close(&real->disk);
    posix_fs_close(&real->index_files);
}

bool outstore_real_has_tmp(const char *folder) {
    DIR *listing = opendir(folder);
    if (listing == NULL) return true;
    bool found = false;
    for (const struct dirent *entry = readdir(listing); entry != NULL; entry = readdir(listing)) {
        if (strstr(entry->d_name, ".tmp") != NULL) found = true;
    }
    (void)closedir(listing);
    return found;
}

uint32_t outstore_real_count_files(const char *folder) {
    DIR *listing = opendir(folder);
    if (listing == NULL) return UINT32_MAX;
    uint32_t count = 0u;
    for (const struct dirent *entry = readdir(listing); entry != NULL; entry = readdir(listing)) {
        if (strcmp(entry->d_name, ".") == 0 || strcmp(entry->d_name, "..") == 0) continue;
        count++;
    }
    (void)closedir(listing);
    return count;
}
