#ifndef TOOLS_HWMETER_HWOTHERS_H
#define TOOLS_HWMETER_HWOTHERS_H

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#include "tools/hwmeter/hwloop.h"
#include "tools/hwmeter/hwread.h"

enum {
    HWOTHERS_GROUPS_MAX = 512,
    HWOTHERS_TOP_MAX = 5,
    HWOTHERS_PATH_MAX = HWLEVEL_PATH_MAX,
    HWOTHERS_PACE_MS = 60000,
    HWOTHERS_LINE_MAX = HWOTHERS_PATH_MAX + 128
};

typedef bool (*hwothers_dir_take)(void *ctx, const char *name);
typedef int64_t (*hwothers_list_dirs)(void *ctx, const char *path, hwothers_dir_take take, void *take_ctx);

typedef struct hwothers_group {
    int64_t cpu_us;
    int64_t mem_kib;
    int32_t parent;
    uint16_t path_len;
    char path[HWOTHERS_PATH_MAX];
} hwothers_group;

typedef struct hwothers_shot {
    hwloop_now now;
    uint32_t count;
    bool truncated;
    bool too_long;
    hwothers_group group[HWOTHERS_GROUPS_MAX];
} hwothers_shot;

typedef struct hwothers_rank {
    uint32_t index[HWOTHERS_TOP_MAX];
    uint32_t count;
} hwothers_rank;

typedef struct hwothers {
    hwloop *loop;
    hwothers_list_dirs list_dirs;
    void *dir_ctx;
    hwothers_shot shots[2];
    int64_t cpu_mille[HWOTHERS_GROUPS_MAX];
    int64_t mem_kib[HWOTHERS_GROUPS_MAX];
    int32_t best_child[HWOTHERS_GROUPS_MAX];
    bool hidden[HWOTHERS_GROUPS_MAX];
    bool emitted[HWOTHERS_GROUPS_MAX];
    hwothers_rank cpu_top;
    hwothers_rank mem_top;
    const char *parent_path;
    size_t parent_len;
    int32_t parent_index;
    bool phase_roots;
    hwothers_shot *active;
    hwothers_group scratch;
    char sys_path[HWREAD_PATH_MAX];
    char line[HWOTHERS_LINE_MAX];
} hwothers;

void hwothers_take_shot(hwothers *others, hwothers_shot *shot);
void hwothers_compute(hwothers *others, const hwothers_shot *before, const hwothers_shot *after, uint32_t span_ms);
bool hwothers_report(hwothers *others, const hwothers_shot *before, const hwothers_shot *after, uint32_t span_ms);
int hwothers_main(int count, char **arguments, hwothers *others);

#endif
