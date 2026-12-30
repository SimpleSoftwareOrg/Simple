#include <inttypes.h>
#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>
#include <stdio.h>
#include <string.h>
#include <sys/resource.h>
#include <sys/syscall.h>
#include <unistd.h>

#include "apps/factory/disk/disk_cli.h"
#include "apps/factory/disk/disk_walk.h"
#include "apps/factory/disk_watch/disk_watch_cli.h"
#include "apps/factory/disk_watch/disk_watch_plan.h"
#include "apps/factory/disk_watch/disk_watch_sys.h"

extern int64_t syscall(int64_t number, ...);

enum {
    DISK_MAIN_USAGE_EXIT = 2,
    DISK_MAIN_LEAST_WORDS = 2,
    DISK_MAIN_NICE_IDLE = 19,
    DISK_MAIN_IOPRIO_WHO_PROCESS = 1,
    DISK_MAIN_IOPRIO_IDLE = 24576,
    DISK_MAIN_MS_PER_SEC = 1000,
    DISK_MAIN_US_PER_SEC = 1000000,
    DISK_MAIN_CHUNK_BYTES = 256
};

static disk_walk_room_t main_room;
static disk_watch_args_t main_watch_args;
static disk_watch_state_t main_watch_state;
static disk_watch_sys_ctx_t main_watch_sys;

static void disk_main_lower_priority(void) {
    int nice_err = setpriority(PRIO_PROCESS, 0u, DISK_MAIN_NICE_IDLE);
    long io_err = syscall(SYS_ioprio_set, DISK_MAIN_IOPRIO_WHO_PROCESS, 0, DISK_MAIN_IOPRIO_IDLE);
    (void)nice_err;
    (void)io_err;
}

static bool disk_main_write_dir(const char *dir) {
    char chunk[DISK_MAIN_CHUNK_BYTES];
    size_t offset = 0u;
    for (;;) {
        size_t len = disk_cli_clean_chunk(dir, offset, chunk, sizeof chunk);
        if (len == 0u) {
            return true;
        }
        if (fwrite(chunk, 1u, len, stdout) != len) {
            return false;
        }
        offset += len;
    }
}

static bool disk_main_write_row(const disk_result_t *res, const char *dir) {
    int wrote = fprintf(stdout, "%" PRIu64 "\t%" PRIu64 "\t%" PRIu64 "\t%" PRId64 "\t%s\t", res->bytes, res->rebuild,
                        res->entries, res->newest_us / DISK_MAIN_US_PER_SEC, disk_walk_state_name(res->state));
    if (wrote < 0 || !disk_main_write_dir(dir) || fputc('\n', stdout) == EOF) {
        return false;
    }
    return fflush(stdout) == 0;
}

static int32_t disk_main_watch(int32_t argc, char **argv) {
    if (!disk_watch_cli_parse(argc, argv, &main_watch_args)) {
        (void)fputs(disk_watch_usage_line(), stderr);
        return DISK_MAIN_USAGE_EXIT;
    }
    disk_main_lower_priority();
    disk_watch_ignore_sigpipe();
    main_watch_sys.room = &main_room;
    disk_watch_cfg_t cfg = {&main_watch_args, &disk_watch_ops_real, &main_watch_sys, disk_watch_sys_pressure};
    return disk_watch_run_held(&cfg, &main_watch_state);
}

int main(int argc, char **argv) {
    disk_args_t args;
    disk_result_t res;
    if (argc >= DISK_MAIN_LEAST_WORDS && argv[1] != NULL && strcmp(argv[1], "watch") == 0) {
        return (int)disk_main_watch((int32_t)argc, argv);
    }
    if (!disk_cli_parse((int32_t)argc, argv, &args)) {
        (void)fputs("usage: factory-disk size SECONDS DIR...\n", stderr);
        return DISK_MAIN_USAGE_EXIT;
    }
    disk_main_lower_priority();
    disk_walk_cfg_t cfg = {&main_room, &disk_walk_sys_real, NULL, args.seconds * DISK_MAIN_MS_PER_SEC};
    for (uint32_t idx = 0u; idx < args.dir_count; idx++) {
        disk_walk_measure(&cfg, args.dirs[idx], &res);
        if (!disk_main_write_row(&res, args.dirs[idx])) {
            return DISK_MAIN_USAGE_EXIT;
        }
    }
    return 0;
}
