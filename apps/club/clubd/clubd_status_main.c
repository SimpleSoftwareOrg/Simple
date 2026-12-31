#include <errno.h>
#include <stdbool.h>
#include <stdint.h>
#include <stdio.h>
#include <string.h>
#include <sys/prctl.h>

#include "apps/club/clubd/clubd_root.h"
#include "apps/club/clubd/clubd_states.h"
#include "apps/club/clubd/clubd_status.h"

enum { DIRECTORY_MODE = 0700, STATUS_ARG_COUNT = 4, STATUS_ARG_FLAG = 2, STATUS_ARG_DIR = 3 };

const char clubd_status_usage[] = "usage: clubd status --dir D";

const char clubd_states_usage[] = "usage: clubd states --dir D";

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

static void print_line(void *context, clubd_line *line) {
    FILE *stream = line->error ? stderr : stdout;
    (void)context;
    line->lost = fwrite(line->text.ptr, 1, line->text.len, stream) != line->text.len || fputc('\n', stream) == EOF;
}

static const clubd_status_sink_ops print_sink_ops = {print_line};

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
    return count == STATUS_ARG_COUNT && strcmp(words[STATUS_ARG_FLAG], "--dir") == 0 && words[STATUS_ARG_DIR][0] != '\0';
}

static void say_error(const char *command, const char *problem) {
    fprintf(stderr, "%s%s\n", command, problem);
}

static int32_t status_of(ports_kfs_t files, clubd_status_sink sink) {
    evreplay_report report;
    return clubd_status_print(files, sink, &report);
}

static int32_t states_of(ports_kfs_t files, clubd_status_sink sink) {
    evreplay_report report;
    return clubd_states_print(files, sink, &report);
}

static const clubd_read_command read_commands[] = {
    {"status", clubd_status_usage, "clubd status", status_of},
    {"states", clubd_states_usage, "clubd states", states_of},
};

int32_t clubd_read(const clubd_read_command *command, int32_t count, char **words) {
    static posix_fs_sys_t table;
    int32_t code;
    if (!usage_valid(count, words)) {
        say_error(command->usage, "");
        return CLUBD_STATUS_USAGE;
    }
    table = clubd_status_table();
    if (posix_fs_open(&status_directory, &table, NULL, (posix_fs_dir_t){words[STATUS_ARG_DIR], DIRECTORY_MODE}) != PORTS_KFS_OK) {
        say_error(command->title, ": cannot open the data directory");
        return CLUBD_STATUS_FAILED;
    }
    code = command->print(posix_fs_port(&status_directory), (clubd_status_sink){NULL, &print_sink_ops});
    posix_fs_close(&status_directory);
    return fflush(stdout) == 0 && ferror(stderr) == 0 ? code : CLUBD_STATUS_FAILED;
}

static bool memory_closed(void) {
    return prctl(PR_SET_DUMPABLE, 0UL, 0UL, 0UL, 0UL) == 0;
}

int32_t clubd_dispatch(int32_t count, char **words) {
    for (size_t index = 0; count > 1 && index < sizeof read_commands / sizeof read_commands[0]; index++) {
        if (strcmp(words[1], read_commands[index].word) == 0) return clubd_read(&read_commands[index], count, words);
    }
    if (!memory_closed()) say_error("clubd", ": the system can still write this server's memory to a core file");
    return root_main(&clubd_root_config, count, words);
}
