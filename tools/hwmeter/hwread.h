#ifndef TOOLS_HWMETER_HWREAD_H
#define TOOLS_HWMETER_HWREAD_H

#include <stddef.h>
#include <stdint.h>

#include "lib/fmt/hwline/hwline.h"
#include "lib/fmt/kernkeys/kernkeys.h"
#include "lib/fmt/kerntables/kerntables.h"
#include "tools/hwmeter/hwlevel.h"

enum { HWREAD_TEXT_MAX = 65536, HWREAD_PATH_MAX = HWLEVEL_PATH_MAX + 64 };

typedef enum hwread_value {
    HWREAD_CPU_LIMIT = 0,
    HWREAD_CPU_US,
    HWREAD_CPU_PERIODS,
    HWREAD_CPU_HELD,
    HWREAD_MEM_LIMIT,
    HWREAD_MEM_USE,
    HWREAD_MEM_CACHE,
    HWREAD_MEM_TMPFS,
    HWREAD_SWAP_LIMIT,
    HWREAD_SWAP_USE,
    HWREAD_CPU_WAIT_US,
    HWREAD_MEM_WAIT_US,
    HWREAD_IO_WAIT_US,
    HWREAD_VALUES
} hwread_value;

typedef struct hwspace {
    int64_t size_kib;
    int64_t free_kib;
    kerndevice device;
} hwspace;

typedef struct hwread_ops {
    int64_t (*read_text)(void *ctx, const char *path, char *into, size_t capacity);
    bool (*space)(void *ctx, const char *path, hwspace *space);
} hwread_ops;

typedef struct hwread {
    const hwread_ops *ops;
    void *ctx;
    char path[HWREAD_PATH_MAX];
    char text[HWREAD_TEXT_MAX];
} hwread;

typedef struct hwread_group {
    int64_t value[HWREAD_VALUES];
} hwread_group;

typedef struct hwshot {
    kerncpus allowed;
    kerncpus threads;
    uint32_t levels;
    uint32_t givens;
    uint32_t whole;
    hwread_group level[HWLEVEL_MAX];
    hwread_group given[HWLEVEL_GIVEN_MAX];
} hwshot;

bool hwread_file(hwread *reader, core_str_t group, const char *file, core_str_t *text);
hwlevel_rc hwread_levels(hwread *reader, core_str_t given, hwlevel_set *set);
void hwread_shot(hwread *reader, const hwlevel_set *set, hwshot *shot);

#endif
