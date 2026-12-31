#ifndef APPS_FACTORY_DISK_WATCH_DISK_WATCH_SYS_H
#define APPS_FACTORY_DISK_WATCH_DISK_WATCH_SYS_H

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#include "apps/factory/disk/disk_walk.h"
#include "apps/factory/disk_watch/disk_watch_plan.h"

enum {
    DISK_WATCH_SYS_PATH_MAX = 512,
    DISK_WATCH_SYS_STATX_SIZE = 256
};

typedef struct disk_watch_statx_ts_t {
    int64_t tv_sec;
    uint32_t tv_nsec;
    int32_t reserved;
} disk_watch_statx_ts_t;

typedef struct disk_watch_statx_t {
    uint32_t stx_mask;
    uint32_t stx_blksize;
    uint64_t stx_attributes;
    uint32_t stx_nlink;
    uint32_t stx_uid;
    uint32_t stx_gid;
    uint16_t stx_mode;
    uint16_t spare_zero;
    uint64_t stx_ino;
    uint64_t stx_size;
    uint64_t stx_blocks;
    uint64_t stx_attributes_mask;
    disk_watch_statx_ts_t stx_atime;
    disk_watch_statx_ts_t stx_btime;
    disk_watch_statx_ts_t stx_ctime;
    disk_watch_statx_ts_t stx_mtime;
    uint32_t stx_rdev_major;
    uint32_t stx_rdev_minor;
    uint32_t stx_dev_major;
    uint32_t stx_dev_minor;
    uint64_t stx_mnt_id;
    uint32_t stx_dio_mem_align;
    uint32_t stx_dio_offset_align;
    uint64_t spare_three[12];
} disk_watch_statx_t;

_Static_assert(sizeof(disk_watch_statx_t) == DISK_WATCH_SYS_STATX_SIZE, "statx size mismatch");

typedef struct disk_watch_wrap_t {
    const disk_watch_tick_ops_t *tick_ops;
    disk_watch_state_t *tick_ctx;
    uint64_t walk_start_ms;
    uint64_t walk_limit_ms;
    bool walk_started;
    bool walk_aborted;
} disk_watch_wrap_t;

typedef struct disk_watch_sys_ctx_t {
    disk_walk_room_t *room;
    disk_watch_statx_t stx_buf;
    unsigned char dents_buf[DISK_DENTS_BYTES];
    char path_buf[DISK_WATCH_SYS_PATH_MAX];
    disk_watch_wrap_t wrap;
} disk_watch_sys_ctx_t;

extern const disk_watch_ops_t disk_watch_ops_real;

void disk_watch_ignore_sigpipe(void);
__attribute__((warn_unused_result)) uint32_t disk_watch_sys_pressure(void *ctx);
__attribute__((warn_unused_result)) disk_watch_pressure_fn disk_watch_sys_brake(uint32_t pressure_high);

#endif
