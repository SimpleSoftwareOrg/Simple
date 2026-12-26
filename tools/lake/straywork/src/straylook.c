#include "tools/lake/straywork/straylook.h"

#include <stddef.h>

#include "lib/base/core/buf.h"
#include "lib/fmt/kernkeys/kernkeys.h"
#include "tools/lake/straywork/strayday.h"
#include "tools/lake/straywork/straystat.h"

enum { STRAYLOOK_PATH_BYTES = 32 };

typedef struct straylook_visit {
    uint32_t process;
    uint32_t mark;
    uint32_t name;
    int64_t now_ms;
    straystat stat;
} straylook_visit;

static bool straylook_file(straylook *look, uint32_t process, const char *file, core_str_t *text) {
    char path[STRAYLOOK_PATH_BYTES];
    core_buf_t into;
    (void)core_buf_init(&into, path, sizeof path);
    core_buf_put_u64(&into, process);
    core_buf_put_char(&into, '/');
    core_buf_put_str(&into, core_str_from_cstr(file));
    return hwread_file(&look->reader, (core_str_t){NULL, 0}, core_buf_cstr(&into), text);
}

static void straylook_end_row(straylook *look, straylook_row *row) {
    look->ended(look->ended_ctx, row);
    look->running--;
    *row = look->row[look->running];
}

static straylook_row *straylook_row_of(straylook *look, uint32_t process) {
    for (uint32_t index = 0; index < look->running; index++) {
        if (look->row[index].process == process) {
            return &look->row[index];
        }
    }
    return NULL;
}

static char straylook_plain(char byte) {
    return byte > ' ' && byte <= '~' && byte != ',' && byte != '"' ? byte : '_';
}

static straylook_row *straylook_begin_row(straylook *look, const straylook_visit *visit, core_str_t group) {
    straylook_row *row = &look->row[look->running];
    if (look->running == STRAYLOOK_STRAYS_MAX) {
        return NULL;
    }
    *row = (straylook_row){.process = visit->process, .name = visit->name, .start = visit->stat.start, .first_ms = visit->now_ms};
    while (row->group_bytes < group.len && row->group_bytes < STRAYLOOK_GROUP_BYTES) {
        row->group[row->group_bytes] = straylook_plain(group.ptr[row->group_bytes]);
        row->group_bytes++;
    }
    look->running++;
    return row;
}

static straylook_row *straylook_row_for(straylook *look, const straylook_visit *visit, core_str_t group, uint32_t *begun) {
    straylook_row *row = straylook_row_of(look, visit->process);
    if (row != NULL && row->start == visit->stat.start && row->name == visit->name) {
        return row;
    }
    if (row != NULL) {
        straylook_end_row(look, row);
    }
    row = straylook_begin_row(look, visit, group);
    *begun += row != NULL ? 1u : 0u;
    return row;
}

static uint64_t straylook_counted(const straylook *look, const straylook_row *row, const straylook_visit *visit) {
    if (look->blind == look->looks) {
        return visit->stat.ticks;
    }
    if (row != NULL) {
        return row->start == visit->stat.start ? row->ticks : 0u;
    }
    return visit->mark < STRAYLOOK_OLD && look->looks - visit->mark > look->blind ? 0u : visit->stat.ticks;
}

static bool straylook_outside(straylook *look, uint32_t process, core_str_t *group) {
    core_str_t text;
    return straylook_file(look, process, "cgroup", &text) && kernkeys_own_group(text, group) && !straylist_booked(look->list, *group);
}

static void straylook_note(straylook *look, straylook_row *row, const straylook_visit *visit) {
    core_str_t text;
    uint64_t peak_kib = 0;
    row->ticks = visit->stat.ticks;
    row->last_ms = visit->now_ms;
    row->look = look->looks;
    if (straylook_file(look, visit->process, "status", &text) && straystat_peak(text, &peak_kib) && peak_kib > row->peak_kib) {
        row->peak_kib = peak_kib;
    }
}

static bool straylook_follow(straylook *look, const straylook_visit *visit, straylook_result *result) {
    uint64_t counted = straylook_counted(look, straylook_row_of(look, visit->process), visit);
    straylook_row *row;
    core_str_t group;
    if (!straylook_outside(look, visit->process, &group)) {
        return false;
    }
    row = straylook_row_for(look, visit, group, &result->begun);
    if (row == NULL) {
        return false;
    }
    result->stray_ticks += visit->stat.ticks > counted ? visit->stat.ticks - counted : 0u;
    straylook_note(look, row, visit);
    return true;
}

static uint32_t straylook_check(straylook *look, straylook_visit *visit, straylook_result *result) {
    core_str_t text;
    uint32_t next = visit->mark < STRAYLOOK_OLD ? visit->mark + 1u : STRAYLOOK_OLD;
    bool due = look->looks == 1u || visit->mark != STRAYLOOK_OLD || visit->process % STRAYLOOK_TURNS == look->looks % STRAYLOOK_TURNS;
    if (!due || !straylook_file(look, visit->process, "stat", &text) || !straystat_read(text, &visit->stat) || visit->stat.ended) {
        return next;
    }
    visit->name = straylist_find(look->list, visit->stat.name);
    return visit->name != STRAYLIST_NO_NAME && straylook_follow(look, visit, result) ? STRAYLOOK_STRAY : next;
}

static void straylook_walk(straylook *look, int64_t now_ms, straylook_result *result) {
    const straylook_set *before = &look->sets[look->last];
    straylook_set *now = &look->sets[1u - look->last];
    uint32_t place = 0;
    for (uint32_t index = 0; index < now->count; index++) {
        straylook_visit visit = {.process = now->process[index], .mark = STRAYLOOK_NEW, .now_ms = now_ms};
        while (place < before->count && before->process[place] < visit.process) {
            place++;
        }
        if (look->looks == 1u) {
            visit.mark = STRAYLOOK_OLD;
        } else if (place < before->count && before->process[place] == visit.process) {
            visit.mark = before->mark[place];
        }
        now->mark[index] = straylook_check(look, &visit, result);
    }
}

static void straylook_sweep(straylook *look) {
    for (uint32_t index = look->running; index > 0u; index--) {
        if (look->row[index - 1u].look != look->looks) {
            straylook_end_row(look, &look->row[index - 1u]);
        }
    }
}

static bool straylook_ready(straylook *look, uint64_t *all_ticks) {
    straylook_set *now = &look->sets[1u - look->last];
    core_str_t text;
    straystat first;
    return hwread_file(&look->reader, (core_str_t){NULL, 0}, "stat", &text) && straystat_busy(text, all_ticks)
        && straylook_file(look, 1, "stat", &text) && straystat_read(text, &first)
        && look->processes(look->processes_ctx, now->process, STRAYLOOK_PROCESSES_MAX, &now->count);
}

bool straylook_take(straylook *look, int64_t now_ms, straylook_result *result) {
    uint64_t all_ticks = 0;
    *result = (straylook_result){0};
    if (!straylook_ready(look, &all_ticks)) {
        return false;
    }
    look->looks++;
    if (look->looks == 1u || strayday_is_gap(look->looked_ms, now_ms)) {
        look->blind = look->looks;
    }
    look->looked_ms = now_ms;
    result->all_ticks = look->blind != look->looks && all_ticks > look->all_ticks ? all_ticks - look->all_ticks : 0u;
    look->all_ticks = all_ticks;
    straylook_walk(look, now_ms, result);
    straylook_sweep(look);
    look->last = 1u - look->last;
    result->running = look->running;
    return true;
}

void straylook_end(straylook *look) {
    while (look->running > 0u) {
        straylook_end_row(look, &look->row[0]);
    }
}
