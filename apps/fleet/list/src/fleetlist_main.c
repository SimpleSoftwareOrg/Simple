#include <errno.h>
#include <inttypes.h>
#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>
#include <stdio.h>

#include "apps/fleet/list/fleetlist.h"
#include "lib/io/posix_fs/posix_fs.h"

enum { DIRECTORY_MODE = 0700, EXPECTED_ARGS = 2 };

static fleetlist main_list;
static posix_fs_t main_files;

static int64_t refuse_mkdir(void *context, const char *path, unsigned mode) {
    bool *missing = context;
    (void)path;
    (void)mode;
    *missing = true;
    return -EROFS;
}

static bool write_text(void *context, const char *text, size_t length) {
    return fwrite(text, 1, length, context) == length;
}

static fleetlist_rc list_folder(const char *path, FILE *output) {
    posix_fs_sys_t system = posix_fs_sys_libc;
    fleetlist_args args = {.write = write_text, .context = output};
    bool missing = path[0] == '\0';
    fleetlist_rc result;
    system.mkdir = refuse_mkdir;
    if (posix_fs_open(&main_files, &system, &missing, (posix_fs_dir_t){path, DIRECTORY_MODE}) != PORTS_KFS_OK) {
        return missing ? FLEETLIST_MISSING : FLEETLIST_READ;
    }
    args.files = posix_fs_port(&main_files);
    result = fleetlist_run(&main_list, &args);
    posix_fs_close(&main_files);
    if (fflush(output) != 0 && result == FLEETLIST_OK) return FLEETLIST_OUTPUT;
    return result;
}

int32_t fleetlist_main(int32_t count, char **words, FILE *output, FILE *errors) {
    static const char *const reasons[] = {
        [FLEETLIST_OK] = "",
        [FLEETLIST_USAGE] = "usage: fleetlist DIR",
        [FLEETLIST_MISSING] = "no folder of that name, or no events.raw in it",
        [FLEETLIST_READ] = "the folder or its events.raw cannot be read",
        [FLEETLIST_FOREIGN] = "events.raw is damaged or not the log of a head; the list ends before that place",
        [FLEETLIST_OUTPUT] = "the list cannot be written",
    };
    fleetlist_rc result = count == EXPECTED_ARGS ? list_folder(words[1], output) : FLEETLIST_USAGE;
    if (result != FLEETLIST_OK) (void)fprintf(errors, "fleetlist: %s\n", reasons[result]);
    else if (main_list.opened.torn_bytes > 0) {
        (void)fprintf(errors, "fleetlist: torn end: %" PRIu64 " bytes after the last whole group are not listed\n",
                      main_list.opened.torn_bytes);
    }
    return (int32_t)result;
}
