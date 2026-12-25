#include "tools/hwwarn/hwwarn.h"

#include <stdbool.h>
#include <stdint.h>
#include <string.h>

#include "tools/hwwarn/src/hwwarn_parts.h"

enum { FRESH_MS = 300000 };

static void begin(hwwarn *warn) {
    memset(&warn->counts, 0, sizeof warn->counts);
    memset(warn->disks, 0, sizeof warn->disks);
    memset(warn->heats, 0, sizeof warn->heats);
    memset(warn->wears, 0, sizeof warn->wears);
    warn->wear_count = 0;
    warn->machine_len = 0;
    warn->newest_ms = 0;
    (void)core_buf_init(&warn->header, warn->header_text, sizeof warn->header_text);
    (void)hwline_write_header(&warn->header);
    (void)core_buf_init(&warn->lines, warn->lines_text, sizeof warn->lines_text);
}

static bool is_old(const hwwarn *warn) {
    return warn->counts.used == 0 || warn->now_ms - warn->newest_ms > FRESH_MS;
}

static bool put_look(const hwwarn *warn, core_buf_t *look) {
    alarmline_look head = {.watcher = core_str_from_cstr("hwwarn"), .at_ms = warn->now_ms, .count = warn->counts.alarms};
    alarmline_look again;
    if (core_buf_len(look) > 0 || !alarmline_write_head(look, &head)) return false;
    core_buf_put_str(look, core_buf_str(&warn->lines));
    return !core_buf_overflow(look) && alarmline_read_look(core_buf_str(look), &again);
}

hwwarn_code hwwarn_look(hwwarn *warn, core_buf_t *look) {
    core_str_t nobody = {NULL, 0};
    hwwarn_code code;
    begin(warn);
    warn->counts.wrong_setting = hwwarn_rules_read(warn->settings, nobody, &warn->rules);
    if (warn->counts.wrong_setting > 0) return HWWARN_SETTINGS;
    code = hwwarn_walk(warn);
    if (code != HWWARN_DONE) return code;
    if (is_old(warn)) return HWWARN_OLD;
    (void)hwwarn_wear_read(warn);
    hwwarn_say(warn);
    return put_look(warn, look) ? HWWARN_DONE : HWWARN_OUTPUT;
}
