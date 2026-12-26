#ifndef TOOLS_LAKE_STRAYWORK_STRAYKEEP_H
#define TOOLS_LAKE_STRAYWORK_STRAYKEEP_H

#include <stdbool.h>
#include <stdint.h>

#include "lib/base/core/buf.h"
#include "lib/base/ports/ports.h"
#include "tools/lake/straywork/strayday.h"
#include "tools/lake/straywork/straylook.h"

enum { STRAYKEEP_DAYS = 90, STRAYKEEP_PAGE = 8, STRAYKEEP_NAME_MAX = 32, STRAYKEEP_ROW_MAX = 400, STRAYKEEP_TEXT_MAX = 524288 };

typedef enum { STRAYKEEP_STRAYS = 0, STRAYKEEP_DAY, STRAYKEEP_KINDS } straykeep_kind;

typedef struct straykeep {
    ports_kfs_t folder;
    strayday day;
    bool marked;
    core_buf_t text;
    ports_kfs_dirent_t entry[STRAYKEEP_PAGE];
    char line[STRAYDAY_LINE_MAX];
    char storage[STRAYKEEP_TEXT_MAX];
} straykeep;

bool straykeep_put_name(core_buf_t *into, straykeep_kind kind, int32_t day);
bool straykeep_take_name(core_str_t name, straykeep_kind kind, int32_t *day);
void straykeep_open(straykeep *keep, ports_kfs_t folder);
bool straykeep_begin(straykeep *keep, int32_t day);
void straykeep_row(straykeep *keep, const straylook_row *row, core_str_t name);
bool straykeep_save(straykeep *keep);
uint32_t straykeep_clean_days(straykeep *keep, int32_t today);

#endif
