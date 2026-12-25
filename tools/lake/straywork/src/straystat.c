#include "tools/lake/straywork/straystat.h"

#include <stddef.h>

#include "lib/base/core/parse.h"
#include "lib/fmt/kerntables/kerntables.h"

enum { STRAYSTAT_USER = 11, STRAYSTAT_SYSTEM = 12, STRAYSTAT_START = 19, STRAYSTAT_REST_LEAST = 3 };

static bool straystat_split(core_str_t text, core_str_t *name, core_str_t *rest) {
    size_t open = core_str_find(text, core_str_from_cstr("("));
    size_t close = text.len;
    while (close > 0u && text.ptr[close - 1u] != ')') {
        close--;
    }
    if (open == CORE_NPOS || close < open + 2u || text.len < close + STRAYSTAT_REST_LEAST || text.ptr[text.len - 1u] != '\n') {
        return false;
    }
    *name = (core_str_t){text.ptr + open + 1u, close - open - 2u};
    *rest = (core_str_t){text.ptr + close + 1u, text.len - close - 1u};
    return true;
}

static bool straystat_number(core_str_t rest, uint32_t place, uint64_t *number) {
    core_str_t field = {NULL, 0};
    for (uint32_t index = 0; index <= place; index++) {
        if (rest.len == 0u) {
            return false;
        }
        (void)core_str_split_once(rest, core_str_from_cstr(" "), &field, &rest);
    }
    return core_parse_u64(field, number);
}

static bool straystat_ticks(core_str_t rest, uint32_t place, uint64_t *ticks) {
    return straystat_number(rest, place, ticks) && *ticks <= STRAYSTAT_TICKS_MOST;
}

bool straystat_read(core_str_t text, straystat *stat) {
    straystat parsed = {0};
    core_str_t rest;
    uint64_t user = 0;
    uint64_t system = 0;
    if (!straystat_split(text, &parsed.name, &rest) || !straystat_ticks(rest, STRAYSTAT_USER, &user)
        || !straystat_ticks(rest, STRAYSTAT_SYSTEM, &system) || !straystat_number(rest, STRAYSTAT_START, &parsed.start)) {
        return false;
    }
    parsed.ticks = user + system;
    parsed.ended = rest.ptr[0] == 'Z' || rest.ptr[0] == 'X';
    *stat = parsed;
    return true;
}

bool straystat_peak(core_str_t text, uint64_t *kib) {
    core_str_t line;
    core_str_t number;
    core_str_t behind;
    if (!core_str_split_once(text, core_str_from_cstr("\nVmHWM:"), NULL, &text)
        || !core_str_split_once(text, core_str_from_cstr("\n"), &line, NULL)) {
        return false;
    }
    return core_str_split_once(core_str_trim(line), core_str_from_cstr(" kB"), &number, &behind) && behind.len == 0u
        && core_parse_u64(number, kib);
}

bool straystat_busy(core_str_t text, uint64_t *ticks) {
    kernrows rows;
    kerncpu_row row;
    uint64_t sum = 0;
    kerntables_open(&rows, text);
    if (!kerntables_cpu(&rows, &row) || !row.all) {
        return false;
    }
    for (kerncpu_tick tick = KERNCPU_USER; tick <= KERNCPU_STEAL; tick++) {
        if (row.ticks[tick] > STRAYSTAT_TICKS_MOST) {
            return false;
        }
        sum += tick == KERNCPU_IDLE || tick == KERNCPU_IOWAIT ? 0u : row.ticks[tick];
    }
    *ticks = sum;
    return true;
}
