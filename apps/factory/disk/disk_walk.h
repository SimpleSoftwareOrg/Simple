#ifndef APPS_FACTORY_DISK_DISK_WALK_H
#define APPS_FACTORY_DISK_DISK_WALK_H

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#include "apps/factory/disk/disk_pace.h"
#include "apps/factory/disk/disk_tag.h"

enum {
    DISK_DEPTH_MAX = 64,
    DISK_DENTS_BYTES = 16384
};

typedef enum disk_state_t {
    DISK_WHOLE = 0,
    DISK_LEAST_TIME = 1,
    DISK_LEAST_DEPTH = 2,
    DISK_LEAST_UNREADABLE = 3
} disk_state_t;

typedef struct disk_result_t {
    uint64_t bytes;
    uint64_t rebuild;
    uint64_t entries;
    int64_t newest_us;
    disk_state_t state;
} disk_result_t;

typedef struct disk_walk_sys_t {
    uint64_t (*now_ms)(void *ctx);
    void (*rest_ms)(void *ctx, uint64_t millis);
    uint32_t (*pressure)(void *ctx);
} disk_walk_sys_t;

typedef struct disk_frame_t {
    int32_t descriptor;
    size_t pos;
    size_t len;
    disk_tag_frame_t tag;
    unsigned char buffer[DISK_DENTS_BYTES];
} disk_frame_t;

typedef struct disk_walk_room_t {
    disk_frame_t frames[DISK_DEPTH_MAX];
} disk_walk_room_t;

typedef struct disk_walk_cfg_t {
    disk_walk_room_t *room;
    const disk_walk_sys_t *sys;
    void *ctx;
    uint64_t limit_ms;
} disk_walk_cfg_t;

extern const disk_walk_sys_t disk_walk_sys_real;

__attribute__((warn_unused_result)) const char *disk_walk_state_name(disk_state_t state);
void disk_walk_measure(const disk_walk_cfg_t *cfg, const char *path, disk_result_t *result);
void disk_walk_measure_high(const disk_walk_cfg_t *cfg, const char *path, disk_result_t *result, uint32_t pressure_high);

#endif
