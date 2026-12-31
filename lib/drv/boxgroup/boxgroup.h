#ifndef LIB_DRV_BOXGROUP_BOXGROUP_H
#define LIB_DRV_BOXGROUP_BOXGROUP_H

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#include "lib/base/core/str.h"
#include "lib/fmt/attemptfile/attemptfile.h"

enum { BOXGROUP_PATH_BYTES = 1024, BOXGROUP_NAME_BYTES = 256, BOXGROUP_TEXT_BYTES = 1024 };

typedef struct boxgroup_sys {
    int64_t (*make)(void *ctx, const char *path);
    int64_t (*remove)(void *ctx, const char *path);
    int64_t (*write)(void *ctx, const char *path, core_str_t text);
    int64_t (*read)(void *ctx, const char *path, char *bytes, size_t capacity);
    int64_t (*list)(void *ctx, const char *path, char *name, size_t capacity);
} boxgroup_sys;

extern const boxgroup_sys boxgroup_sys_libc;

typedef enum boxgroup_limit {
    BOXGROUP_MEMORY = 1,
    BOXGROUP_WEIGHT = 2,
    BOXGROUP_OPERATIONS = 4,
    BOXGROUP_WRITTEN = 8,
    BOXGROUP_PROCESSES = 16
} boxgroup_limit;

typedef struct boxgroup_limits {
    uint64_t memory_bytes;
    uint64_t written_bytes;
    uint64_t disk_operations;
    uint64_t processes;
    uint32_t cpu_weight;
    uint32_t disk_major;
    uint32_t disk_minor;
} boxgroup_limits;

typedef enum boxgroup_rc { BOXGROUP_OK = 0, BOXGROUP_BUSY, BOXGROUP_NOT_LIMITED, BOXGROUP_FAILED, BOXGROUP_WRONG_CALL } boxgroup_rc;

typedef struct boxgroup_config {
    const boxgroup_sys *sys;
    void *sys_ctx;
    core_str_t parent;
    boxgroup_limits limits;
    bool must;
} boxgroup_config;

typedef enum boxgroup_controller {
    BOXGROUP_CTRL_MEMORY = 1,
    BOXGROUP_CTRL_CPU = 2,
    BOXGROUP_CTRL_IO = 4,
    BOXGROUP_CTRL_PIDS = 8
} boxgroup_controller;

typedef struct boxgroup {
    boxgroup_config config;
    uint32_t not_limited;
    uint32_t not_handed_down;
    bool left_behind;
    bool opened;
    bool made;
    char folder[BOXGROUP_PATH_BYTES];
    char path[BOXGROUP_PATH_BYTES];
    char text[BOXGROUP_TEXT_BYTES];
} boxgroup;

__attribute__((warn_unused_result)) bool boxgroup_init(boxgroup *group, const boxgroup_config *config, const attemptfile_key *key);
__attribute__((warn_unused_result)) boxgroup_rc boxgroup_open(boxgroup *group);
__attribute__((warn_unused_result)) boxgroup_rc boxgroup_enter(boxgroup *group);
__attribute__((warn_unused_result)) boxgroup_rc boxgroup_leave(boxgroup *group);
__attribute__((warn_unused_result)) attemptfile_cause boxgroup_cause(boxgroup *group);
__attribute__((warn_unused_result)) boxgroup_rc boxgroup_close(boxgroup *group);

#endif
