#include <errno.h>
#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>
#include <stdio.h>
#include <string.h>

#include "lib/base/core/parse.h"
#include "lib/io/posix_fs/posix_fs.h"
#include "tools/measure/print/measureprint.h"

enum { MAIN_PATH_BYTES = 4096, MAIN_DIRECTORY_MODE = 0700 };

static measureprint main_print;
static char main_directory[MAIN_PATH_BYTES];
static posix_fs_sys_t main_reading;
static posix_fs_t main_files;

static int64_t refuse_mkdir(void *context, const char *path, unsigned mode) {
    (void)context;
    (void)path;
    (void)mode;
    return -EROFS;
}

static int64_t open_for_reading(void *context, int directory, const char *name, posix_fs_open_kind_t kind) {
    if (kind != POSIX_FS_OPEN_READ) return -EROFS;
    return posix_fs_sys_libc.openat(context, directory, name, kind);
}

static int64_t refuse_rename(void *context, int directory, const char *from, const char *target) {
    (void)context;
    (void)directory;
    (void)from;
    (void)target;
    return -EROFS;
}

static int64_t refuse_unlink(void *context, int directory, const char *name) {
    (void)context;
    (void)directory;
    (void)name;
    return -EROFS;
}

static bool write_out(void *context, const char *text, size_t length) {
    (void)context;
    return fwrite(text, 1, length, stdout) == length;
}

static bool split_path(const char *path, core_str_t *name) {
    const char *slash = strrchr(path, '/');
    size_t bytes = slash == NULL ? 0 : (size_t)(slash - path);
    if (bytes >= sizeof main_directory) return false;
    if (slash == NULL) memcpy(main_directory, ".", 2);
    if (slash == path) memcpy(main_directory, "/", 2);
    if (bytes > 0) memcpy(main_directory, path, bytes);
    if (bytes > 0) main_directory[bytes] = '\0';
    *name = core_str_from_cstr(slash == NULL ? path : slash + 1);
    return name->len > 0;
}

static bool open_directory(const char *path, core_str_t *name) {
    if (!split_path(path, name)) return false;
    main_reading = posix_fs_sys_libc;
    main_reading.mkdir = refuse_mkdir;
    main_reading.openat = open_for_reading;
    main_reading.renameat = refuse_rename;
    main_reading.unlinkat = refuse_unlink;
    return posix_fs_open(&main_files, &main_reading, NULL, (posix_fs_dir_t){main_directory, MAIN_DIRECTORY_MODE}) == PORTS_KFS_OK;
}

static measureprint_rc print_file(const char *path, measureprint_ask *ask) {
    measureprint_rc result;
    if (!open_directory(path, &ask->name)) return MEASUREPRINT_E_FILE;
    ask->files = posix_fs_port(&main_files);
    result = measureprint_run(&main_print, ask);
    posix_fs_close(&main_files);
    return fflush(stdout) != 0 && result == MEASUREPRINT_GOOD ? MEASUREPRINT_E_OUTPUT : result;
}

int main(int count, char **arguments) {
    static const char *const reasons[] = {"", "no such kind", "the file cannot be read, or is no measurement file",
                                          "a record is damaged or no measurement", "a record of an unknown source",
                                          "more than 1024 sources", "the output cannot be written"};
    measureprint_ask ask = {.write = write_out};
    measureprint_rc result;
    if (count < 3 || count > 4 || (count == 4 && !core_parse_u64(core_str_from_cstr(arguments[3]), &ask.after))) {
        (void)fputs("usage: measureprint KIND FILE [AFTER]\n", stderr);
        return MEASUREPRINT_E_KIND;
    }
    ask.kind = core_str_from_cstr(arguments[1]);
    result = print_file(arguments[2], &ask);
    if (result != MEASUREPRINT_GOOD) (void)fprintf(stderr, "measureprint: %s\n", reasons[result]);
    return (int)result;
}
