#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>
#include <string.h>

#include "lib/fmt/alarmline/src/alarmline_rules.h"

enum {
    HEAD_MARK,
    HEAD_WATCHER,
    HEAD_TIME,
    HEAD_FIELDS
};

bool alarmline_next(core_str_t *rest, alarmline *alarm) {
    core_str_t line = {NULL, 0};
    core_str_t behind = {NULL, 0};
    if (rest != NULL && rest->ptr != NULL && core_str_split_once(*rest, core_str_from_cstr("\n"), &line, &behind)) {
        line.len++;
    }
    if (!alarmline_read(line, alarm)) return false;
    *rest = behind;
    return true;
}

static bool is_twice(core_str_t rest, core_str_t begin) {
    core_str_t line;
    while (core_str_split_once(rest, core_str_from_cstr("\n"), &line, &rest)) {
        if (core_str_starts_with(line, begin)) return true;
    }
    return false;
}

static bool alarms_right(const alarmline_look *look) {
    core_str_t rest = look->alarms;
    core_str_t begin = rest;
    alarmline alarm;
    uint32_t seen = 0;
    while (seen < look->count && alarmline_next(&rest, &alarm)) {
        begin.len = sizeof "alarm-1\t\t\t" - 1u + alarm.kind.len + alarm.subject.len;
        if (is_twice(rest, begin)) return false;
        begin.ptr = rest.ptr;
        seen++;
    }
    return rest.len == 0u && seen == look->count;
}

static bool take_head(core_str_t text, alarmline_look *look) {
    core_str_t fields[HEAD_FIELDS];
    core_str_t head;
    uint64_t count = 0;
    if (!core_str_split_once(text, core_str_from_cstr("\n"), &head, &look->alarms)) return false;
    if (!alarmline_take_fields(&head, fields, HEAD_FIELDS)) return false;
    if (!alarmline_number(head, &count) || count > ALARMLINE_ALARMS_MOST) return false;
    look->count = count & UINT32_MAX;
    look->watcher = fields[HEAD_WATCHER];
    return core_str_eq(fields[HEAD_MARK], core_str_from_cstr("look-1"))
        && alarmline_name_ok(look->watcher)
        && alarmline_number(fields[HEAD_TIME], &look->at_ms);
}

bool alarmline_read_look(core_str_t text, alarmline_look *look) {
    if (look == NULL) return false;
    memset(look, 0, sizeof *look);
    if (text.ptr != NULL && take_head(text, look) && alarms_right(look)) return true;
    memset(look, 0, sizeof *look);
    return false;
}
