#include "tools/hwmeter/hwjudge.h"

#include "lib/base/core/parse.h"

static const int64_t hwtruth_most = INT64_C(1) << 40u;

static const char *const hwtruth_names[HWTRUTH_KINDS] = {
    [HWTRUTH_CPU] = "cpu",
    [HWTRUTH_MEMORY] = "memory",
    [HWTRUTH_TMPFS] = "tmpfs",
    [HWTRUTH_CACHE] = "cache",
    [HWTRUTH_DISK] = "disk",
};

const char *hwtruth_name(hwtruth_kind kind) {
    return kind < HWTRUTH_KINDS ? hwtruth_names[kind] : "";
}

bool hwtruth_kind_read(core_str_t text, hwtruth_kind *kind) {
    for (hwtruth_kind index = HWTRUTH_CPU; index < HWTRUTH_KINDS; index++) {
        if (core_str_eq(text, core_str_from_cstr(hwtruth_names[index]))) {
            *kind = index;
            return true;
        }
    }
    return false;
}

static bool hwtruth_valid(const hwtruth *truth) {
    const int64_t *number = truth->number;
    return truth->kind < HWTRUTH_KINDS && number[HWTRUTH_START_MS] >= 0 && number[HWTRUTH_START_MS] <= number[HWTRUTH_FULL_MS]
        && number[HWTRUTH_FULL_MS] < number[HWTRUTH_END_MS] && number[HWTRUTH_AMOUNT] > 0 && number[HWTRUTH_AMOUNT] <= hwtruth_most;
}

bool hwtruth_write(core_buf_t *into, const hwtruth *truth) {
    core_buf_put_str(into, core_str_from_cstr(hwtruth_name(truth->kind)));
    for (uint32_t index = 0; index < HWTRUTH_NUMBERS; index++) {
        core_buf_put_char(into, ' ');
        core_buf_put_u64(into, (uint64_t)truth->number[index]);
    }
    core_buf_put_char(into, '\n');
    return hwtruth_valid(truth) && !core_buf_overflow(into);
}

bool hwtruth_read(core_str_t text, hwtruth *truth) {
    core_str_t field;
    bool more = core_str_split_once(text, core_str_from_cstr(" "), &field, &text);
    if (!hwtruth_kind_read(field, &truth->kind)) {
        return false;
    }
    for (uint32_t index = 0; index < HWTRUTH_NUMBERS; index++) {
        uint64_t number = 0;
        more = more && core_str_split_once(text, core_str_from_cstr(" "), &field, &text) == (index + 1u < HWTRUTH_NUMBERS);
        if (!more || !core_parse_u64(field, &number) || number > INT64_MAX) {
            return false;
        }
        truth->number[index] = (int64_t)number;
    }
    return hwtruth_valid(truth);
}
