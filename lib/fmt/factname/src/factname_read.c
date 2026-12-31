#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>
#include <string.h>

#include "lib/base/core/narrow.h"
#include "lib/fmt/factname/src/factname_internal.h"

enum { LETTERS_FROM = 10, NO_DIGIT = 16 };

static uint32_t digit_of(uint32_t letter) {
    if (letter >= '0' && letter <= '9') return letter - '0';
    if (letter >= 'a' && letter <= 'f') return letter - 'a' + LETTERS_FROM;
    return NO_DIGIT;
}

static bool take_mark(core_str_t *rest, const char *mark) {
    size_t length = strlen(mark);
    if (rest->len < length || memcmp(rest->ptr, mark, length) != 0) return false;
    rest->ptr += length;
    rest->len -= length;
    return true;
}

static bool take_number(core_str_t *rest, const factname_row *row, uint64_t *value) {
    uint64_t found = 0;
    size_t length = 0;
    while (length < rest->len) {
        uint32_t digit = digit_of((unsigned char)rest->ptr[length]);
        if (digit >= row->base) break;
        if (found > (row->most - digit) / row->base) return false;
        found = found * row->base + digit;
        length++;
    }
    if (length == 0u) return false;
    if (length > 1u && rest->ptr[0] == '0') return false;
    if (found < row->least) return false;
    *value = found;
    rest->ptr += length;
    rest->len -= length;
    return true;
}

static bool take_part(core_str_t *rest, uint32_t part, factname_values *values) {
    const factname_row *row = &factname_rows[part];
    return take_mark(rest, row->mark) && take_number(rest, row, &values->part[part]);
}

static bool take_line(core_str_t *rest, factname_values *values) {
    if (take_mark(rest, ".latest")) {
        values->line = FACTNAME_LATEST;
        return true;
    }
    if (take_mark(rest, ".good")) {
        values->line = FACTNAME_GOOD;
        return true;
    }
    values->line = FACTNAME_CHANGE;
    return take_part(rest, FACTNAME_LINE, values);
}

static bool read_parts(core_str_t text, factname_part last, factname_values *values) {
    core_str_t rest = text;
    memset(values, 0, sizeof *values);
    for (uint32_t part = FACTNAME_CLUSTER; part <= (uint32_t)last; part++) {
        bool taken = part == FACTNAME_LINE ? take_line(&rest, values) : take_part(&rest, part, values);
        if (!taken) return false;
    }
    return rest.len == 0u;
}

static bool event_from(const factname_values *values, factname_event *event) {
    factname_event parsed = {.number = values->part[FACTNAME_NUMBER]};
    bool good = core_narrow_u32(values->part[FACTNAME_CLUSTER], &parsed.cluster) &&
                core_narrow_u32(values->part[FACTNAME_LIST], &parsed.list) &&
                core_narrow_u32(values->part[FACTNAME_WRITER], &parsed.writer) &&
                core_narrow_u32(values->part[FACTNAME_SYSTEM], &parsed.system);
    if (good) *event = parsed;
    return good;
}

bool factname_event_read(core_str_t text, factname_event *event) {
    factname_values values;
    memset(event, 0, sizeof *event);
    return read_parts(text, FACTNAME_NUMBER, &values) && event_from(&values, event);
}

bool factname_run_read(core_str_t text, factname_run *run) {
    factname_values values;
    factname_run parsed = {0};
    memset(run, 0, sizeof *run);
    if (!read_parts(text, FACTNAME_BOOT, &values) || !event_from(&values, &parsed.event)) return false;
    parsed.line = values.line;
    parsed.change = values.part[FACTNAME_LINE];
    parsed.boot = values.part[FACTNAME_BOOT];
    if (!core_narrow_u32(values.part[FACTNAME_PROJECT], &parsed.project) ||
        !core_narrow_u32(values.part[FACTNAME_MACHINE], &parsed.machine)) return false;
    *run = parsed;
    return true;
}
