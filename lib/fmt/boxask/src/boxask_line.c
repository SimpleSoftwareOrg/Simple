#include "lib/fmt/boxask/src/boxask_line.h"

#include "lib/base/core/parse.h"

static const char line_break[] = "\n";
static const char line_space[] = " ";

const boxask_range boxask_ranges[BOXASK_NUMBERS] = {
    [BOXASK_USER] = {"user ", 1, INT32_MAX},
    [BOXASK_GROUP] = {"group ", 1, INT32_MAX},
    [BOXASK_PROCESSOR] = {"processor ", 1, 1024000},
    [BOXASK_MEMORY] = {"memory ", 6291456, INT64_MAX},
    [BOXASK_OPERATIONS] = {"operations ", 1, 1000000000},
    [BOXASK_PROCESSES] = {"processes ", 1, 4194304},
    [BOXASK_SECONDS] = {"seconds ", 1, 604800},
};

bool boxask_line(core_str_t *rest, const char *mark, core_str_t *value) {
    core_str_t start = core_str_from_cstr(mark);
    core_str_t line;
    core_str_t after;
    if (!core_str_starts_with(*rest, start)) return false;
    if (!core_str_split_once(*rest, core_str_from_cstr(line_break), &line, &after)) return false;
    *value = (core_str_t){line.ptr + start.len, line.len - start.len};
    *rest = after;
    return true;
}

bool boxask_line_is(core_str_t *rest, const char *line) {
    core_str_t value;
    return boxask_line(rest, line, &value) && value.len == 0u;
}

void boxask_halves(core_str_t value, core_str_t *first, core_str_t *second) {
    (void)core_str_split_once(value, core_str_from_cstr(line_space), first, second);
}

bool boxask_number_read(core_str_t text, uint64_t *number) {
    if (text.len > 1u && text.ptr[0] == '0') return false;
    return core_parse_u64(text, number);
}

bool boxask_numbers_read(core_str_t *rest, uint64_t numbers[BOXASK_NUMBERS]) {
    for (uint32_t index = 0; index < BOXASK_NUMBERS; index++) {
        core_str_t value;
        if (!boxask_line(rest, boxask_ranges[index].mark, &value) || !boxask_number_read(value, &numbers[index])) return false;
    }
    return true;
}
