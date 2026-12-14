#include <errno.h>
#include <stdbool.h>
#include <stdint.h>
#include <stdio.h>
#include <string.h>

#include "apps/club/clubd/clubd_root.h"
#include "apps/club/clubd/clubd_status.h"

enum { DIRECTORY_MODE = 0700 };

const char clubd_status_usage[] = "usage: clubd status --dir D";

static posix_fs_t status_directory;

static int64_t refuse_path(void *context, const char *path, unsigned mode) {
    (void)context;
    (void)path;
    (void)mode;
    return -EROFS;
}

static int64_t refuse_write(void *context, int descriptor, const void *bytes, size_t length) {
    (void)context;
    (void)descriptor;
    (void)bytes;
    (void)length;
    return -EROFS;
}

static int64_t refuse_truncate(void *context, int descriptor, uint64_t length) {
    (void)context;
    (void)descriptor;
    (void)length;
    return -EROFS;
}

static int64_t refuse_chmod(void *context, int descriptor, unsigned mode) {
    (void)context;
    (void)descriptor;
    (void)mode;
    return -EROFS;
}

static int64_t refuse_rename(void *context, int directory, const char *from, const char *into) {
    (void)context;
    (void)directory;
    (void)from;
    (void)into;
    return -EROFS;
}

static int64_t refuse_unlink(void *context, int directory, const char *name) {
    (void)context;
    (void)directory;
    (void)name;
    return -EROFS;
}

static bool print_line(void *context, bool error, core_str_t text) {
    FILE *stream = error ? stderr : stdout;
    (void)context;
    return fwrite(text.ptr, 1, text.len, stream) == text.len && fputc('\n', stream) != EOF;
}

posix_fs_sys_t clubd_status_table(void) {
    posix_fs_sys_t table = posix_fs_sys_libc;
    table.mkdir = refuse_path;
    table.write = refuse_write;
    table.ftruncate = refuse_truncate;
    table.fchmod = refuse_chmod;
    table.renameat = refuse_rename;
    table.unlinkat = refuse_unlink;
    return table;
}

static bool usage_valid(int32_t count, char **words) {
    return count == 4 && strcmp(words[2], "--dir") == 0 && words[3][0] != '\0';
}

static int32_t say_usage(void) {
    fputs(clubd_status_usage, stderr);
    fputc('\n', stderr);
    return CLUBD_STATUS_USAGE;
}

int32_t clubd_status_main(int32_t count, char **words) {
    static posix_fs_sys_t table;
    evreplay_report report;
    int32_t code;
    if (!usage_valid(count, words)) return say_usage();
    table = clubd_status_table();
    if (posix_fs_open(&status_directory, &table, NULL, words[3], DIRECTORY_MODE) != PORTS_KFS_OK) {
        fputs("clubd status: cannot open the data directory\n", stderr);
        return CLUBD_STATUS_FAILED;
    }
    code = clubd_status_print(posix_fs_port(&status_directory), (clubd_status_sink){NULL, print_line}, &report);
    posix_fs_close(&status_directory);
    if (fflush(stdout) != 0) return CLUBD_STATUS_FAILED;
    return code;
}

int32_t clubd_dispatch(int32_t count, char **words) {
    if (count > 1 && strcmp(words[1], "status") == 0) return clubd_status_main(count, words);
    return root_main(&clubd_root_config, count, words);
}
