#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#include "apps/club/app/club_shape.h"
#include "lib/base/core/buf.h"
#include "lib/base/core/str.h"

enum { DIGIT_ZERO = '0', DIGIT_NINE = '9', DECIMAL = 10 };

enum { FROM_SYSTEM = 1, FROM_CATALOG = 2, FROM_INDEX = 3, FROM_ENTRY = 4, INTO_SYSTEM = 5, CATALOG_NAME = 3, CATALOG_COUNT = 4 };

enum { ROW_SYSTEM = 2, SYSTEM_NAME = 2, ROW_INDEX = 5, ROW_NAME = 6 };

typedef struct shape_text {
    core_str_t lines[CLUB_SHAPE_LINES];
    uint32_t count;
} shape_text;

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
        core_str_halve(rest, core_str_from_cstr(" "), &head, &rest);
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

static bool retired_in(const shape_text *text, core_str_t route) {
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
        if (word_is(lock->lines[line], 0, "system") && core_str_eq(word(lock->lines[line], SYSTEM_NAME), name)) return true;
    }
    return false;
}

static club_shape_finding fail(club_shape_report *report, club_shape_finding finding, uint32_t line, core_str_t row) {
    report->finding = finding;
    report->line = line + 1u;
    report->row = row.ptr;
    report->row_bytes = row.len;
    return finding;
}

static club_shape_finding judge_systems(club_shape_report *report) {
    uint32_t seen = 0;
    for (uint32_t line = 0; line < g_lock.count; line++) {
        core_str_t row = g_lock.lines[line];
        if (!word_is(row, 0, "system")) continue;
        while (seen < g_build.count && !word_is(g_build.lines[seen], 0, "system")) seen++;
        if (seen == g_build.count || !core_str_eq(g_build.lines[seen], row)) return fail(report, CLUB_SHAPE_SYSTEMS, line, row);
        seen++;
    }
    return CLUB_SHAPE_SAME;
}

static bool catalog_kept(core_str_t row) {
    core_str_t count = word(row, CATALOG_COUNT);
    size_t key = count.ptr == NULL ? 0 : (size_t)(count.ptr - row.ptr);
    for (uint32_t line = 0; key > 0 && line < g_build.count; line++) {
        core_str_t other = g_build.lines[line];
        if (other.len < key || !core_str_eq((core_str_t){other.ptr, key}, (core_str_t){row.ptr, key})) continue;
        return number(after(other, key)) >= number(count);
    }
    return false;
}

static club_shape_finding judge_catalogs(club_shape_report *report) {
    for (uint32_t line = 0; line < g_lock.count; line++) {
        core_str_t row = g_lock.lines[line];
        if (word_is(row, 0, "catalog") && !catalog_kept(row)) return fail(report, CLUB_SHAPE_CATALOG, line, row);
    }
    return CLUB_SHAPE_SAME;
}

static club_shape_finding judge_new_routes(club_shape_report *report) {
    for (uint32_t line = 0; line < g_build.count; line++) {
        core_str_t row = g_build.lines[line];
        if (!word_is(row, 0, "route") || listed(&g_lock, row) || retired_in(&g_lock, row)) continue;
        if (kind_known(&g_lock, row) && system_known(&g_lock, word(row, INTO_SYSTEM))) {
            return fail(report, CLUB_SHAPE_UNSAFE, line, row);
        }
    }
    return CLUB_SHAPE_SAME;
}

static core_str_t row_address(core_str_t row) {
    core_str_t first = word(row, ROW_SYSTEM);
    core_str_t last = word(row, ROW_INDEX);
    if (first.ptr == NULL || last.ptr == NULL) return (core_str_t){NULL, 0};
    return (core_str_t){first.ptr, (size_t)(last.ptr - first.ptr) + last.len};
}

static core_str_t row_at(const shape_text *text, core_str_t address) {
    for (uint32_t line = 0; address.len > 0 && line < text->count; line++) {
        core_str_t row = text->lines[line];
        if (word_is(row, 0, "declare") && core_str_eq(row_address(row), address)) return row;
    }
    return (core_str_t){NULL, 0};
}

static bool emptied(core_str_t row) {
    return word_is(row, ROW_NAME, "retired") && word(row, ROW_NAME + 1).len == 0;
}

static club_shape_finding judge_used_rows(club_shape_report *report) {
    for (uint32_t line = 0; line < g_lock.count; line++) {
        core_str_t row = g_lock.lines[line];
        core_str_t now;
        if (!word_is(row, 0, "declare") || listed(&g_build, row)) continue;
        now = row_at(&g_build, row_address(row));
        if (now.len == 0 || (emptied(row) && !emptied(now))) return fail(report, CLUB_SHAPE_USED_UP, line, row);
    }
    return CLUB_SHAPE_SAME;
}

static club_shape_finding judge_rows(club_shape_report *report) {
    for (uint32_t line = 0; line < g_lock.count; line++) {
        core_str_t row = g_lock.lines[line];
        if (!word_is(row, 0, "declare") || listed(&g_build, row)) continue;
        if (!emptied(row_at(&g_build, row_address(row)))) return fail(report, CLUB_SHAPE_UNSAFE, line, row);
    }
    return CLUB_SHAPE_SAME;
}

static club_shape_finding judge_gone(club_shape_report *report) {
    for (uint32_t line = 0; line < g_lock.count; line++) {
        core_str_t row = g_lock.lines[line];
        if (word_is(row, 0, "route") && !listed(&g_build, row) && !retired_in(&g_build, row)) {
            return fail(report, CLUB_SHAPE_REMOVED, line, row);
        }
        if (word_is(row, 0, "retired") && !listed(&g_build, row)) return fail(report, CLUB_SHAPE_RETIRED, line, row);
    }
    return CLUB_SHAPE_SAME;
}

static club_shape_finding judge_stale(club_shape_report *report) {
    uint32_t line = 0;
    while (line < g_lock.count && line < g_build.count && core_str_eq(g_lock.lines[line], g_build.lines[line])) line++;
    if (line == g_lock.count && line == g_build.count) return CLUB_SHAPE_SAME;
    return fail(report, CLUB_SHAPE_STALE, line, line < g_build.count ? g_build.lines[line] : (core_str_t){"", 0});
}

static club_shape_finding (*const g_checks[])(club_shape_report *report) = {judge_used_rows, judge_systems, judge_catalogs, judge_new_routes,
                                                                         judge_rows,      judge_gone,    judge_stale};

static bool is_shape(const shape_text *text) {
    return text->count > 0 && word_is(text->lines[0], 0, "shape");
}

club_shape_finding club_shape_compare(core_str_t lock, core_str_t built, club_shape_report *report) {
    const core_str_t none = {"", 0};
    club_shape_finding finding;
    *report = (club_shape_report){CLUB_SHAPE_SAME, 0, "", 0};
    if (built.len == 0 || !split_lines(built, &g_build) || !is_shape(&g_build)) return fail(report, CLUB_SHAPE_ROOM, 0, none);
    if (lock.ptr == NULL || !split_lines(lock, &g_lock) || !is_shape(&g_lock)) return fail(report, CLUB_SHAPE_LOCK, 0, none);
    finding = CLUB_SHAPE_SAME;
    for (size_t index = 0; index < sizeof g_checks / sizeof g_checks[0] && finding == CLUB_SHAPE_SAME; index++) {
        finding = g_checks[index](report);
    }
    return finding;
}

static const char *const g_advice[] = {
    [CLUB_SHAPE_SAME] = "the shape matches the lock",
    [CLUB_SHAPE_STALE] = "the lock is stale; regenerate it with club_shape_print (apps/club/app README)",
    [CLUB_SHAPE_SYSTEMS] = "systems are append-only: never remove, rename or reorder one",
    [CLUB_SHAPE_CATALOG] = "catalogs are append-only: never remove, renumber, rename or shrink one",
    [CLUB_SHAPE_UNSAFE] = "not rollback-safe (EVLINK_UNSAFE): a known kind newly routed into a known system",
    [CLUB_SHAPE_REMOVED] = "declare it retired or keep it",
    [CLUB_SHAPE_RETIRED] = "the retired list is append-only",
    [CLUB_SHAPE_USED_UP] = "the index of a declare row that was ever live is used up: keep the row with an empty name",
    [CLUB_SHAPE_LOCK] = "the lock is not a shape",
    [CLUB_SHAPE_ROOM] = "the shape does not fit CLUB_SHAPE_BYTES or CLUB_SHAPE_LINES",
};

static const char *const g_steps[] = {
    [CLUB_SHAPE_SYSTEMS] = "not rollback-safe: add systems at the end; anything else is a planned manual deploy",
    [CLUB_SHAPE_CATALOG] = "add kinds at the end; a new version of a fact is a new entry in two deploys, readers first",
    [CLUB_SHAPE_UNSAFE] = "not rollback-safe: route a new kind or into a new system, or plan a manual deploy",
    [CLUB_SHAPE_REMOVED] = "move the route to retired, and let the live build deliver its records first",
    [CLUB_SHAPE_RETIRED] = "put the route back in the retired list",
    [CLUB_SHAPE_USED_UP] = "keep the row with an empty name (an endpoint as it is) and give a new tool the next free index",
    [CLUB_SHAPE_LOCK] = "restore the lock or regenerate it with club_shape_print",
    [CLUB_SHAPE_ROOM] = "regenerate the lock with club_shape_print",
};

static const char ROW_STEP[] = "keep every declare row where it is and append new ones; to retire a row, except an endpoint, empty its name";

static const char ROW_ADVICE[] = "declare rows are append-only: a row's index and name are persisted (declare.row, "
                                 "endpoints.verdict, mcpserve.pending); append new rows after the last of their kind";

static const char *const g_heads[] = {
    [CLUB_SHAPE_UNSAFE] = "route added",
    [CLUB_SHAPE_REMOVED] = "route removed",
    [CLUB_SHAPE_RETIRED] = "retired route gone",
    [CLUB_SHAPE_ROOM] = NULL,
};

static void put_text(core_buf_t *out, const char *text) {
    core_buf_put_str(out, core_str_from_cstr(text));
}

static void put_route(core_buf_t *out, const char *head, core_str_t row) {
    put_text(out, head);
    put_text(out, ": ");
    core_buf_put_str(out, word(row, FROM_SYSTEM));
    core_buf_put_char(out, ' ');
    core_buf_put_str(out, word(row, FROM_ENTRY));
    put_text(out, " -> ");
    core_buf_put_str(out, word(row, INTO_SYSTEM));
    put_text(out, "; ");
}

static void put_line(core_buf_t *out, const club_shape_report *report) {
    put_text(out, "line ");
    core_buf_put_u64(out, report->line);
    put_text(out, ": ");
    core_buf_put_str(out, (core_str_t){report->row, report->row_bytes});
    put_text(out, "; ");
}

static void say_row(core_buf_t *out, const club_shape_report *report) {
    put_line(out, report);
    put_text(out, ROW_ADVICE);
}

static bool has_line(club_shape_finding finding) {
    return finding == CLUB_SHAPE_SYSTEMS || finding == CLUB_SHAPE_CATALOG || finding == CLUB_SHAPE_STALE || finding == CLUB_SHAPE_USED_UP;
}

static void say_route(core_buf_t *out, const club_shape_report *report, core_str_t row) {
    if (g_heads[report->finding] != NULL) put_route(out, g_heads[report->finding], row);
    if (has_line(report->finding)) put_line(out, report);
    put_text(out, g_advice[report->finding]);
}

size_t club_shape_say(const club_shape_report *report, char *out, size_t cap) {
    core_buf_t text;
    core_str_t row;
    if (report == NULL || out == NULL || (uint32_t)report->finding > CLUB_SHAPE_ROOM) return 0;
    if (!core_buf_init(&text, out, cap)) return 0;
    row = (core_str_t){report->row, report->row_bytes};
    if (report->finding == CLUB_SHAPE_UNSAFE && word_is(row, 0, "declare")) {
        say_row(&text, report);
    } else {
        say_route(&text, report, row);
    }
    return core_buf_overflow(&text) ? 0 : core_buf_len(&text);
}

const char *club_shape_step(const club_shape_report *report) {
    if (report == NULL || (uint32_t)report->finding > CLUB_SHAPE_ROOM) return NULL;
    if (report->finding == CLUB_SHAPE_UNSAFE && word_is((core_str_t){report->row, report->row_bytes}, 0, "declare")) return ROW_STEP;
    return g_steps[report->finding];
}
