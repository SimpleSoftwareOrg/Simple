#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>
#include <string.h>

#include "lib/base/core/narrow.h"
#include "lib/base/core/parse.h"
#include "lib/fmt/hwline/src/hwline_names.h"

static bool hwline_take_field(core_str_t *rest, core_str_t *field) {
    return core_str_split_once(*rest, core_str_from_cstr(","), field, rest);
}

static bool hwline_parse_number(core_str_t field, uint64_t limit, uint64_t *number) {
    uint64_t parsed = 0;
    if (field.len > 1u && field.ptr[0] == '0') {
        return false;
    }
    if (!core_parse_u64(field, &parsed) || parsed > limit) {
        return false;
    }
    *number = parsed;
    return true;
}

static bool hwline_take_u32(core_str_t *rest, uint32_t *into) {
    core_str_t field;
    uint64_t number = 0;
    if (!hwline_take_field(rest, &field) || !hwline_parse_number(field, UINT32_MAX, &number)) {
        return false;
    }
    return core_narrow_u32(number, into);
}

static bool hwline_take_time(core_str_t *rest, int64_t *into) {
    core_str_t field;
    uint64_t number = 0;
    if (!hwline_take_field(rest, &field) || !hwline_parse_number(field, INT64_MAX, &number)) {
        return false;
    }
    *into = (int64_t)number;
    return true;
}

static bool hwline_take_fold(core_str_t *rest, hwline_fold *into) {
    core_str_t field;
    if (!hwline_take_field(rest, &field)) {
        return false;
    }
    for (hwline_fold fold = HWLINE_FOLD_ONE; fold <= HWLINE_FOLD_MAX; fold++) {
        if (core_str_eq(field, core_str_from_cstr(hwline_fold_name(fold)))) {
            *into = fold;
            return true;
        }
    }
    return false;
}

static bool hwline_take_machine(core_str_t *rest, hwline *line) {
    core_str_t field;
    uint8_t name_len = 0;
    if (!hwline_take_field(rest, &field) || !hwline_label_valid(field.ptr, field.len) || !core_narrow_u8(field.len, &name_len)) {
        return false;
    }
    memcpy(line->machine, field.ptr, field.len);
    line->machine_len = name_len;
    return true;
}

static bool hwline_take_value(core_str_t *rest, int64_t *into) {
    if (rest->len > 0u && rest->ptr[0] == ',') {
        *into = HWLINE_UNKNOWN;
        rest->ptr++;
        rest->len--;
        return true;
    }
    return hwline_take_time(rest, into);
}

static bool hwline_take_values(core_str_t *rest, hwline *line) {
    for (uint32_t column = 0; column < HWLINE_VALUES; column++) {
        if (!hwline_take_value(rest, &line->value[column])) {
            return false;
        }
    }
    return true;
}

static bool hwline_take_line(core_str_t rest, hwline *line) {
    return hwline_take_time(&rest, &line->at_ms)
        && hwline_take_u32(&rest, &line->span_ms)
        && hwline_take_fold(&rest, &line->fold)
        && hwline_take_u32(&rest, &line->seen)
        && hwline_take_machine(&rest, line)
        && hwline_take_values(&rest, line)
        && core_str_eq(rest, core_str_from_cstr("1\n"));
}

bool hwline_read(core_str_t text, hwline *line) {
    if (line == NULL) {
        return false;
    }
    memset(line, 0, sizeof *line);
    if (text.ptr != NULL && text.len <= HWLINE_WORST && hwline_take_line(text, line)) {
        return true;
    }
    memset(line, 0, sizeof *line);
    return false;
}
