#include "lib/drv/outindex/tests/outindex_real.h"

#include <dirent.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <unistd.h>

enum { FOLDER_MODE = 0700, FOLDER_BYTES = 512, PATH_BYTES = 1024 };

static char folder[FOLDER_BYTES];
static char path[PATH_BYTES];
static posix_fs_sys_t quick_sys;

static int64_t no_sync(void *context, int descriptor) {
    (void)context;
    (void)descriptor;
    return 0;
}

const char *outreal_folder(void) {
    return folder;
}

bool outreal_begin(void) {
    const char *base = getenv("TMPDIR");
    const char *under = base == NULL || base[0] == '\0' ? "." : base;
    posix_fs_t made;
    const int32_t bytes = snprintf(folder, sizeof folder, "%s/outindex-%ld", under, (long)getpid());
    quick_sys = posix_fs_sys_libc;
    quick_sys.fsync = no_sync;
    if (bytes <= 0 || bytes >= FOLDER_BYTES || posix_fs_open(&made, &quick_sys, NULL, (posix_fs_dir_t){folder, FOLDER_MODE}) != PORTS_KFS_OK) return false;
    posix_fs_close(&made);
    return true;
}

bool outreal_end(void) {
    DIR *listing = opendir(folder);
    if (listing == NULL) return false;
    for (const struct dirent *entry = readdir(listing); entry != NULL; entry = readdir(listing)) {
        if (strcmp(entry->d_name, ".") == 0 || strcmp(entry->d_name, "..") == 0) continue;
        (void)snprintf(path, sizeof path, "%s/%s", folder, entry->d_name);
        (void)unlink(path);
    }
    return closedir(listing) == 0 && rmdir(folder) == 0;
}

outindex_rc outreal_open(outreal *real) {
    bool good = posix_clock_init_real(&real->clock);
    for (size_t place = 0; place < OUTREAL_LOCKS; place++) good = pflock_init_real(&real->locks[place]) && good;
    if (!good || posix_fs_open(&real->files, &quick_sys, NULL, (posix_fs_dir_t){folder, FOLDER_MODE}) != PORTS_KFS_OK) return OUTINDEX_FAILED;
    const outindex_ports ports = {.files = posix_fs_port(&real->files),
                                  .clock = posix_clock_port(&real->clock),
                                  .folder = core_str_from_cstr(folder),
                                  .file_lock = pflock_port(&real->locks[0]),
                                  .slot_lock = pflock_port(&real->locks[1]),
                                  .pins_lock = pflock_port(&real->locks[2]),
                                  .probe_lock = pflock_port(&real->locks[3])};
    return outindex_open(&real->index, &ports);
}

void outreal_close(outreal *real) {
    outindex_close(&real->index);
    posix_fs_close(&real->files);
}

outindex_digest outreal_digest(uint64_t number) {
    outindex_digest digest = {{0}};
    memcpy(digest.bytes, &number, sizeof number);
    memset(digest.bytes + sizeof number, 'd', sizeof digest.bytes - sizeof number);
    return digest;
}

outindex_result outreal_result(uint64_t number) {
    return (outindex_result){.key = outreal_digest(number), .digest = outreal_digest(~number), .workspace = 1, .edit = number, .hour = 496000};
}
