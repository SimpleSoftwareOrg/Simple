#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#include "apps/club/app/club_shape.h"
#include "lib/base/core/str.h"

enum { DIGIT_ZERO = '0', DIGIT_NINE = '9', DECIMAL = 10 };

enum { FROM_SYSTEM = 1, FROM_CATALOG = 2, FROM_INDEX = 3, INTO_SYSTEM = 5, CATALOG_NAME = 3, CATALOG_COUNT = 4 };

typedef struct shape_text {
    core_str_t lines[CLUB_SHAPE_LINES];
    uint32_t count;
} shape_text;

static char g_built[CLUB_SHAPE_BYTES];
static shape_text g_lock;
static shape_text g_build;

static bool split_lines(core_str_t text, shape_text *into) {
    core_str_t rest = text;
    into->count = 0;
    while (rest.len > 0) {
        core_str_t line;
        bool more = core_str_split_once(rest, core_str_from_cstr("\n"), &line, &rest);
        if (!more) return false;
        if (into->count == CLUB_SHAPE_LINES) return false;
        into->lines[into->count] = line;
        into->count++;
    }
    return true;
}

static core_str_t word(core_str_t line, uint16_t wanted) {
    core_str_t rest = line;
    core_str_t head = rest;
    for (uint16_t index = 0; index <= wanted; index++) {
        if (rest.len == 0) return (core_str_t){NULL, 0};
        (void)core_str_split_once(rest, core_str_from_cstr(" "), &head, &rest);
    }
    return head;
}

static bool word_is(core_str_t line, uint16_t wanted, const char *text) {
    return core_str_eq(word(line, wanted), core_str_from_cstr(text));
}

static uint64_t number(core_str_t text) {
    uint64_t value = 0;
    for (size_t index = 0; index < text.len; index++) {
        uint8_t digit = (uint8_t)text.ptr[index];
        if (digit < DIGIT_ZERO || digit > DIGIT_NINE) break;
        if (value < UINT32_MAX) value = value * DECIMAL + (uint64_t)(digit - DIGIT_ZERO);
    }
    return value;
}

static bool listed(const shape_text *text, core_str_t line) {
    for (uint32_t index = 0; index < text->count; index++) {
        if (core_str_eq(text->lines[index], line)) return true;
    }
    return false;
}

static core_str_t after(core_str_t line, size_t skip) {
    if (line.len < skip) return (core_str_t){NULL, 0};
    return (core_str_t){line.ptr + skip, line.len - skip};
}

static bool replaced(const shape_text *text, core_str_t route) {
    core_str_t tuple = after(route, sizeof "route" - 1u);
    for (uint32_t index = 0; index < text->count; index++) {
        core_str_t other = text->lines[index];
        if (word_is(other, 0, "retired") && core_str_eq(after(other, sizeof "retired" - 1u), tuple)) return true;
    }
    return false;
}

static bool kind_known(const shape_text *lock, core_str_t route) {
    core_str_t system = word(route, FROM_SYSTEM);
    core_str_t catalog = word(route, FROM_CATALOG);
    uint64_t index = number(word(route, FROM_INDEX));
    for (uint32_t line = 0; line < lock->count; line++) {
        core_str_t row = lock->lines[line];
        if (!word_is(row, 0, "catalog") || !core_str_eq(word(row, 1), system)) continue;
        if (core_str_eq(word(row, CATALOG_NAME), catalog)) return index < number(word(row, CATALOG_COUNT));
    }
    return false;
}

static bool system_known(const shape_text *lock, core_str_t name) {
    for (uint32_t line = 0; line < lock->count; line++) {
        if (word_is(lock->lines[line], 0, "system") && core_str_eq(word(lock->lines[line], 2), name)) return true;
    }
    return false;
}

static club_shape_finding fail(club_shape_report *report, club_shape_finding finding, uint32_t line) {
    report->finding = finding;
    report->line = line + 1u;
    return finding;
}

static club_shape_finding judge_systems(club_shape_report *report) {
    uint32_t seen = 0;
    for (uint32_t line = 0; line < g_lock.count; line++) {
        core_str_t row = g_lock.lines[line];
        if (!word_is(row, 0, "system")) continue;
        while (seen < g_build.count && !word_is(g_build.lines[seen], 0, "system")) seen++;
        if (seen == g_build.count || !core_str_eq(g_build.lines[seen], row)) return fail(report, CLUB_SHAPE_SYSTEMS, line);
        seen++;
    }
    return CLUB_SHAPE_SAME;
}

static club_shape_finding judge_new_routes(club_shape_report *report) {
    for (uint32_t line = 0; line < g_build.count; line++) {
        core_str_t row = g_build.lines[line];
        if (!word_is(row, 0, "route") || listed(&g_lock, row)) continue;
        if (kind_known(&g_lock, row) && system_known(&g_lock, word(row, INTO_SYSTEM))) {
            return fail(report, CLUB_SHAPE_UNSAFE, line);
        }
    }
    return CLUB_SHAPE_SAME;
}

static club_shape_finding judge_gone(club_shape_report *report) {
    for (uint32_t line = 0; line < g_lock.count; line++) {
        core_str_t row = g_lock.lines[line];
        if (word_is(row, 0, "route") && !listed(&g_build, row) && !replaced(&g_build, row)) {
            return fail(report, CLUB_SHAPE_REMOVED, line);
        }
        if (word_is(row, 0, "retired") && !listed(&g_build, row)) return fail(report, CLUB_SHAPE_RETIRED, line);
    }
    return CLUB_SHAPE_SAME;
}

static club_shape_finding judge_stale(club_shape_report *report) {
    uint32_t line = 0;
    while (line < g_lock.count && line < g_build.count && core_str_eq(g_lock.lines[line], g_build.lines[line])) line++;
    if (line == g_lock.count && line == g_build.count) return CLUB_SHAPE_SAME;
    return fail(report, CLUB_SHAPE_STALE, line);
}

club_shape_finding club_shape_judge(const ev_application *application, const char *lock, size_t bytes,
                                    club_shape_report *report) {
    size_t built = club_shape_write(application, g_built, sizeof g_built);
    club_shape_finding finding;
    report->finding = CLUB_SHAPE_SAME;
    report->line = 0;
    if (built == 0 || !split_lines((core_str_t){g_built, built}, &g_build)) return fail(report, CLUB_SHAPE_ROOM, 0);
    if (lock == NULL || !split_lines((core_str_t){lock, bytes}, &g_lock)) return fail(report, CLUB_SHAPE_LOCK, 0);
    if (g_lock.count == 0 || !word_is(g_lock.lines[0], 0, "shape")) return fail(report, CLUB_SHAPE_LOCK, 0);
    finding = judge_systems(report);
    if (finding == CLUB_SHAPE_SAME) finding = judge_new_routes(report);
    if (finding == CLUB_SHAPE_SAME) finding = judge_gone(report);
    if (finding == CLUB_SHAPE_SAME) finding = judge_stale(report);
    return finding;
}
