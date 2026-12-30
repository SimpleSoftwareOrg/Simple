#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#include "lib/fmt/alarmline/src/alarmline_rules.h"

static void put_text(core_buf_t *into, core_str_t text) {
    core_buf_put_str(into, text);
    core_buf_put_char(into, '\t');
}

static void put_number(core_buf_t *into, uint64_t number) {
    core_buf_put_u64(into, number);
    core_buf_put_char(into, '\t');
}

static void put_number_or_none(core_buf_t *into, uint64_t number) {
    if (number != 0u) core_buf_put_u64(into, number);
    core_buf_put_char(into, '\t');
}

static bool is_kept(core_buf_t *into, const core_buf_t *before) {
    if (!core_buf_overflow(into)) return true;
    core_buf_truncate(into, core_buf_len(before));
    *into = *before;
    return false;
}

bool alarmline_write(core_buf_t *into, const alarmline *alarm) {
    core_buf_t before;
    if (into == NULL || alarm == NULL || !alarmline_ok(alarm)) return false;
    before = *into;
    put_text(into, core_str_from_cstr("alarm-1"));
    put_text(into, alarm->kind);
    put_text(into, alarm->subject);
    put_number(into, alarm->since_ms);
    put_number_or_none(into, alarm->until_ms);
    put_number_or_none(into, alarm->run);
    put_text(into, alarm->title);
    core_buf_put_str(into, alarm->words);
    core_buf_put_char(into, '\n');
    return is_kept(into, &before);
}

bool alarmline_write_head(core_buf_t *into, const alarmline_look *look) {
    core_buf_t before;
    if (into == NULL || look == NULL) return false;
    if (look->count > ALARMLINE_ALARMS_MOST || !alarmline_name_ok(look->watcher)) return false;
    before = *into;
    put_text(into, core_str_from_cstr("look-1"));
    put_text(into, look->watcher);
    put_number(into, look->at_ms);
    core_buf_put_u64(into, look->count);
    core_buf_put_char(into, '\n');
    return is_kept(into, &before);
}
