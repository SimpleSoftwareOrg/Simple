#ifndef TOOLS_HWMETER_HWDISK_H
#define TOOLS_HWMETER_HWDISK_H

#include <stdbool.h>
#include <stdint.h>

#include "lib/fmt/hwline/hwline.h"
#include "lib/fmt/kerntables/kerntables.h"
#include "tools/hwmeter/hwread.h"

enum { HWDISK_MAX = 64, HWDISK_FOLDERS = 2, HWDISK_NAME_MAX = 32 };

typedef enum hwdisk_count { HWDISK_READ_OPS = 0, HWDISK_WRITE_OPS, HWDISK_READ_BYTES, HWDISK_WRITE_BYTES, HWDISK_COUNTS } hwdisk_count;

typedef struct hwdisk_folders {
    const char *path[HWDISK_FOLDERS];
    uint32_t count;
} hwdisk_folders;

typedef struct hwdisk_one {
    kerndevice device;
    char name[HWDISK_NAME_MAX];
    uint64_t done[HWDISK_COUNTS];
    uint32_t write_ms;
    uint32_t busy_ms;
} hwdisk_one;

typedef struct hwdisk_watched {
    hwspace space;
    hwdisk_one disk;
    bool has_space;
    bool has_disk;
} hwdisk_watched;

typedef struct hwdisk_ours {
    uint64_t done[HWDISK_COUNTS];
    bool known;
} hwdisk_ours;

typedef struct hwdisk_shot {
    hwdisk_one disk[HWDISK_MAX];
    hwdisk_watched folder[HWDISK_FOLDERS];
    hwdisk_ours given[HWLEVEL_GIVEN_MAX];
    uint32_t disks;
    uint32_t givens;
    bool known;
} hwdisk_shot;

void hwdisk_read(hwread *reader, const hwlevel_set *set, const hwdisk_folders *folders, hwdisk_shot *shot);
void hwdisk_read_counters(hwread *reader, const hwlevel_set *set, const hwdisk_shot *before, hwdisk_shot *shot);
void hwdisk_fill(const hwdisk_shot *before, const hwdisk_shot *after, hwline *line);

#endif
