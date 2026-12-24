#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#include "lib/fmt/hwline/src/hwline_names.h"

static bool hwline_valid(const hwline *line) {
    if (line->at_ms < 0 || hwline_fold_name(line->fold) == NULL || !hwline_label_valid(line->machine, line->machine_len)) {
        return false;
    }
    for (uint32_t column = 0; column < HWLINE_VALUES; column++) {
        if (line->value[column] < HWLINE_UNKNOWN) {
            return false;
        }
    }
    return true;
}

static void hwline_put_number(core_buf_t *into, uint64_t number) {
    core_buf_put_u64(into, number);
    core_buf_put_char(into, ',');
}

static void hwline_put_head(core_buf_t *into, const hwline *line) {
    hwline_put_number(into, (uint64_t)line->at_ms);
    hwline_put_number(into, line->span_ms);
    core_buf_put_str(into, core_str_from_cstr(hwline_fold_name(line->fold)));
    core_buf_put_char(into, ',');
    hwline_put_number(into, line->seen);
    core_buf_put(into, line->machine, line->machine_len);
    core_buf_put_char(into, ',');
}

static void hwline_put_values(core_buf_t *into, const hwline *line) {
    for (uint32_t column = 0; column < HWLINE_VALUES; column++) {
        if (line->value[column] != HWLINE_UNKNOWN) {
            core_buf_put_u64(into, (uint64_t)line->value[column]);
        }
        core_buf_put_char(into, ',');
    }
}

static bool hwline_kept(core_buf_t *into, const core_buf_t *before) {
    if (!core_buf_overflow(into)) {
        return true;
    }
    core_buf_truncate(into, core_buf_len(before));
    *into = *before;
    return false;
}

bool hwline_write_header(core_buf_t *into) {
    core_buf_t before;
    if (into == NULL || core_buf_overflow(into)) {
        return false;
    }
    before = *into;
    for (uint32_t place = 0; place < HWLINE_COLUMNS; place++) {
        core_buf_put_str(into, core_str_from_cstr(hwline_name(place)));
        core_buf_put_char(into, place + 1u < HWLINE_COLUMNS ? ',' : '\n');
    }
    return hwline_kept(into, &before);
}

bool hwline_write(core_buf_t *into, const hwline *line) {
    core_buf_t before;
    if (into == NULL || line == NULL || core_buf_overflow(into) || !hwline_valid(line)) {
        return false;
    }
    before = *into;
    hwline_put_head(into, line);
    hwline_put_values(into, line);
    core_buf_put_str(into, core_str_from_cstr("1\n"));
    return hwline_kept(into, &before);
}
