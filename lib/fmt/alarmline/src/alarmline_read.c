#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>
#include <string.h>

#include "lib/base/core/parse.h"
#include "lib/fmt/alarmline/src/alarmline_rules.h"

enum {
    FIELD_MARK,
    FIELD_KIND,
    FIELD_SUBJECT,
    FIELD_SINCE,
    FIELD_UNTIL,
    FIELD_RUN,
    FIELD_TITLE,
    FIELDS
};

bool alarmline_take_fields(core_str_t *rest, core_str_t *fields, uint32_t count) {
    core_str_t tab = core_str_from_cstr("\t");
    for (uint32_t place = 0; place < count; place++) {
        if (!core_str_split_once(*rest, tab, &fields[place], rest)) return false;
    }
    return true;
}

bool alarmline_number(core_str_t field, uint64_t *number) {
    if (field.len > 1u && field.ptr[0] == '0') return false;
    return core_parse_u64(field, number);
}

static bool number_or_none(core_str_t field, uint64_t *number) {
    if (field.len == 0u) return true;
    return alarmline_number(field, number) && *number != 0u;
}

static bool take_line(core_str_t rest, alarmline *alarm) {
    core_str_t fields[FIELDS];
    core_str_t behind;
    if (!alarmline_take_fields(&rest, fields, FIELDS)) return false;
    if (!core_str_split_once(rest, core_str_from_cstr("\n"), &alarm->words, &behind)) return false;
    alarm->kind = fields[FIELD_KIND];
    alarm->subject = fields[FIELD_SUBJECT];
    alarm->title = fields[FIELD_TITLE];
    return behind.len == 0u
        && core_str_eq(fields[FIELD_MARK], core_str_from_cstr("alarm-1"))
        && alarmline_number(fields[FIELD_SINCE], &alarm->since_ms)
        && number_or_none(fields[FIELD_UNTIL], &alarm->until_ms)
        && number_or_none(fields[FIELD_RUN], &alarm->run)
        && alarmline_ok(alarm);
}

bool alarmline_read(core_str_t text, alarmline *alarm) {
    if (alarm == NULL) return false;
    memset(alarm, 0, sizeof *alarm);
    if (text.ptr != NULL && take_line(text, alarm)) return true;
    memset(alarm, 0, sizeof *alarm);
    return false;
}
