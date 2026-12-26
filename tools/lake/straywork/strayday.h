#ifndef TOOLS_LAKE_STRAYWORK_STRAYDAY_H
#define TOOLS_LAKE_STRAYWORK_STRAYDAY_H

#include <stdbool.h>
#include <stdint.h>

#include "lib/base/core/buf.h"
#include "lib/base/core/str.h"

enum { STRAYDAY_MS = 86400000, STRAYDAY_LEAST_MS = 82800000, STRAYDAY_GAP_MS = 10000, STRAYDAY_LINE_MAX = 192, STRAYDAY_DATE_BYTES = 8 };

typedef enum { STRAYDAY_NOT_WATCHED = 0, STRAYDAY_CLEAN, STRAYDAY_STRAYS } strayday_state;

typedef struct strayday {
    int32_t day;
    int64_t until_ms;
    int64_t watched_ms;
    uint64_t strays;
    uint64_t stray_ticks;
    uint64_t all_ticks;
} strayday;

int32_t strayday_of(int64_t at_ms);
strayday strayday_begin(int32_t day);
bool strayday_is_gap(int64_t from_ms, int64_t to_ms);
void strayday_watch(strayday *day, int64_t from_ms, int64_t to_ms);
void strayday_add(strayday *day, uint64_t strays, uint64_t stray_ticks, uint64_t all_ticks);
strayday_state strayday_judge(const strayday *day);
bool strayday_put_date(core_buf_t *into, int32_t day);
bool strayday_take_date(core_str_t text, int32_t *day);
bool strayday_write(core_buf_t *into, const strayday *day);
bool strayday_read(core_str_t text, strayday *day);

#endif
