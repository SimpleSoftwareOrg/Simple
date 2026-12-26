#include <string.h>

#include "lib/base/core/parse.h"
#include "lib/fmt/eutime/eutime.h"
#include "tools/lake/tickets/laketickets_sides.h"

static laketickets_run *find_or_add_run(laketickets_days *days, core_str_t name) {
    laketickets_run *run;
    for (uint32_t index = 0; index < days->run_count; index++) {
        if (core_str_eq((core_str_t){days->runs[index].name, days->runs[index].length}, name)) return &days->runs[index];
    }
    if (days->run_count >= LAKETICKETS_PROJECTS_MOST) return NULL;
    run = &days->runs[days->run_count++];
    memcpy(run->name, name.ptr, name.len);
    run->length = (uint32_t)name.len;
    run->equal = 0;
    run->last = -1;
    run->is_good = false;
    return run;
}

static void days_keep(laketickets_run *run, int32_t day, bool good) {
    if (run->last == day) {
        run->is_good = run->is_good && good;
        if (!run->is_good) run->equal = 0;
        return;
    }
    if (!run->is_good || run->last + 1 != day) run->equal = 0;
    run->equal = good ? run->equal + 1 : 0;
    run->is_good = good;
    run->last = day;
}

static bool parse_u32(core_str_t text, uint32_t *out) {
    uint64_t value = 0;
    if (!core_parse_u64(text, &value) || value > UINT32_MAX) return false;
    *out = (uint32_t)value;
    return true;
}

static bool split_group(core_str_t *rest, core_str_t fields[3]) {
    bool more;
    if (!core_str_split_once(*rest, (core_str_t){"\t", 1}, &fields[0], rest)) return false;
    if (!core_str_split_once(*rest, (core_str_t){"\t", 1}, &fields[1], rest)) return false;
    more = core_str_split_once(*rest, (core_str_t){"\t", 1}, &fields[2], rest);
    return !more || rest->len > 0;
}

static bool take_group(laketickets_days *days, int32_t day, core_str_t *rest) {
    core_str_t fields[3];
    uint32_t compared = 0;
    uint32_t differences = 0;
    laketickets_run *run;
    if (!split_group(rest, fields)) return false;
    if (fields[0].len == 0 || fields[0].len > LAKETICKETS_NAME_BYTES) return false;
    if (!parse_u32(fields[1], &compared) || !parse_u32(fields[2], &differences)) return false;
    run = find_or_add_run(days, fields[0]);
    if (run == NULL) return false;
    days_keep(run, day, compared > 0 && differences == 0);
    return true;
}

bool laketickets_days_line(laketickets_days *days, core_str_t line) {
    core_str_t date;
    core_str_t rest;
    int32_t day = 0;
    uint32_t groups = 0;
    if (days == NULL || (line.ptr == NULL && line.len > 0)) return false;
    if (!core_str_split_once(line, (core_str_t){"\t", 1}, &date, &rest)) return false;
    if (!eutime_day_from_text(date, &day) || day < days->last) return false;
    while (rest.len > 0) {
        if (!take_group(days, day, &rest)) return false;
        groups++;
    }
    if (groups == 0) return false;
    days->last = day;
    return true;
}

uint32_t laketickets_days_equal(const laketickets_days *days, uint32_t run_index, int32_t today) {
    const laketickets_run *run;
    if (days == NULL || run_index >= days->run_count) return 0;
    run = &days->runs[run_index];
    if (run->last < 0 || run->last < today - 1) return 0;
    return run->equal;
}
