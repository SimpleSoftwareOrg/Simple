#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>
#include <string.h>

#include "lib/base/core/parse.h"
#include "lib/base/core/narrow.h"
#include "systems/factory_crew/work/limits/src/limits_glue.h"

enum { MICROS_IN_MILLI = 1000 };

typedef enum {
    COLUMN_ACCOUNT = 0,
    COLUMN_WINDOW,
    COLUMN_USED,
    COLUMN_RESET,
    COLUMN_INFERRED,
    COLUMN_PACE,
    COLUMN_EARLY,
    COLUMN_LATE,
    COLUMN_STATE,
    COLUMN_NEWEST,
    COLUMNS
} table_column;

static const char *const states[] = {
    [CREW_LIMIT_EMPTY] = "empty",
    [CREW_LIMIT_STALE] = "stale",
    [CREW_LIMIT_NO_PACE] = "no-rate",
    [CREW_LIMIT_NO_RESET] = "unknown-reset",
    [CREW_LIMIT_LASTS] = "lasts",
    [CREW_LIMIT_MAY_EMPTY] = "may-empty",
    [CREW_LIMIT_EMPTIES] = "empties",
};

static bool split(core_str_t line, core_str_t *columns) {
    static const core_str_t tab = {"\t", 1};
    core_str_t rest = line;
    for (uint32_t index = 0; index + 1 < COLUMNS; index++) {
        if (!core_str_split_once(rest, tab, &columns[index], &rest)) return false;
    }
    columns[COLUMNS - 1] = rest;
    return columns[COLUMN_ACCOUNT].len > 0 && columns[COLUMN_WINDOW].len > 0;
}

static bool read_state(core_str_t text, uint8_t *state) {
    for (uint8_t index = CREW_LIMIT_EMPTY; index <= CREW_LIMIT_EMPTIES; index++) {
        if (!core_str_eq(text, core_str_from_cstr(states[index]))) continue;
        *state = index;
        return true;
    }
    return false;
}

static bool read_number(core_str_t text, uint64_t most, uint64_t *value) {
    *value = 0;
    return text.len == 0 || (core_parse_u64(text, value) && *value <= most);
}

static bool read_time(core_str_t text, int64_t *time_us) {
    uint64_t time_ms;
    if (!read_number(text, INT64_MAX / MICROS_IN_MILLI, &time_ms)) return false;
    *time_us = (int64_t)time_ms * MICROS_IN_MILLI;
    return true;
}

static uint8_t bit_of(core_str_t text, uint8_t bit) {
    return text.len > 0 ? bit : 0;
}

static uint8_t known_of(const core_str_t *columns) {
    return bit_of(columns[COLUMN_USED], CREW_LIMIT_KNOWN_USED) | bit_of(columns[COLUMN_RESET], CREW_LIMIT_KNOWN_RESET) |
           bit_of(columns[COLUMN_PACE], CREW_LIMIT_KNOWN_PACE) | bit_of(columns[COLUMN_EARLY], CREW_LIMIT_KNOWN_EARLY) |
           bit_of(columns[COLUMN_LATE], CREW_LIMIT_KNOWN_LATE);
}

static bool read_times(const core_str_t *columns, crew_limit_seen *seen) {
    return read_time(columns[COLUMN_RESET], &seen->resets_us) && read_time(columns[COLUMN_EARLY], &seen->early_end_us) &&
           read_time(columns[COLUMN_LATE], &seen->late_end_us) && read_time(columns[COLUMN_NEWEST], &seen->read_us);
}

static bool read_line(core_str_t line, limits_line *read) {
    core_str_t columns[COLUMNS];
    uint64_t used;
    uint64_t pace;
    uint64_t inferred;
    if (!split(line, columns) || !read_state(columns[COLUMN_STATE], &read->seen.state)) return false;
    if (!read_number(columns[COLUMN_USED], UINT32_MAX, &used) || !read_times(columns, &read->seen)) return false;
    if (!read_number(columns[COLUMN_PACE], UINT64_MAX, &pace) || !read_number(columns[COLUMN_INFERRED], 1, &inferred)) return false;
    read->seen.used_ppm = core_at_most_u32(used, UINT32_MAX);
    read->seen.pace_ppm_per_hour = core_at_most_u32(pace, UINT32_MAX);
    read->seen.known = known_of(columns);
    read->seen.source = CREW_FROM_USAGE;
    read->account = columns[COLUMN_ACCOUNT];
    read->window = columns[COLUMN_WINDOW];
    return true;
}

static int order_of(core_str_t left, core_str_t right) {
    size_t least = left.len < right.len ? left.len : right.len;
    int order = least == 0 ? 0 : memcmp(left.ptr, right.ptr, least);
    if (order != 0 || left.len == right.len) return order;
    return left.len < right.len ? -1 : 1;
}

static bool comes_after(const limits_line *line, const limits_line *before) {
    int order = order_of(line->account, before->account);
    return order > 0 || (order == 0 && order_of(line->window, before->window) > 0);
}

bool limits_next_line(core_str_t *rest, limits_line *line) {
    static const core_str_t line_end = {"\n", 1};
    core_str_t text;
    memset(line, 0, sizeof *line);
    return core_str_split_once(*rest, line_end, &text, rest) && read_line(text, line);
}

static bool is_end(core_str_t line, uint64_t lines) {
    static const core_str_t word = {"end\t", 4};
    uint64_t told;
    if (!core_str_starts_with(line, word)) return false;
    return core_parse_u64((core_str_t){line.ptr + word.len, line.len - word.len}, &told) && told == lines;
}

bool limits_is_whole(core_str_t table) {
    static const core_str_t line_end = {"\n", 1};
    core_str_t rest = table;
    core_str_t last = table;
    limits_line before = {0};
    limits_line line;
    uint64_t lines = 0;
    while (limits_next_line(&rest, &line)) {
        if (!comes_after(&line, &before)) return false;
        before = line;
        last = rest;
        lines++;
    }
    return core_str_split_once(last, line_end, &last, &rest) && rest.len == 0 && is_end(last, lines);
}
