#ifndef TOOLS_HWMETER_HWKEEP_H
#define TOOLS_HWMETER_HWKEEP_H

#include <stdbool.h>
#include <stdint.h>

#include "lib/base/ports/ports.h"
#include "lib/fmt/hwline/hwline.h"
#include "tools/hwmeter/hwfold.h"
#include "tools/hwmeter/hwname.h"

enum { HWKEEP_LINES_MAX = 64, HWKEEP_PAGE = 8, HWKEEP_TEXT_MAX = (HWKEEP_LINES_MAX + 1) * HWLINE_LONGEST };

typedef struct hwkeep_file {
    char name[HWNAME_LENGTH + 1];
    bool open;
    int64_t period;
    size_t size;
    int64_t lost;
    int64_t told;
} hwkeep_file;

typedef struct hwkeep_days {
    int64_t day[HWNAME_KINDS];
} hwkeep_days;

extern const hwkeep_days hwkeep_usual;

typedef struct hwkeep {
    ports_kfs_t folder;
    hwkeep_days days;
    hwkeep_file file[HWNAME_KINDS];
    int64_t first_ms;
    uint32_t waiting;
    size_t header;
    core_buf_t text;
    hwfold minute;
    hwline summary;
    ports_kfs_dirent_t entry[HWKEEP_PAGE];
    char storage[HWKEEP_TEXT_MAX];
} hwkeep;

void hwkeep_open(hwkeep *keep, ports_kfs_t folder, const hwkeep_days *days);
void hwkeep_add(hwkeep *keep, hwline *line);
bool hwkeep_flush(hwkeep *keep);

#endif
