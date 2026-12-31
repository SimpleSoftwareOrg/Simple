#include <string.h>

#include "lib/base/core/narrow.h"
#include "lib/base/core/parse.h"
#include "lib/fmt/relplan/src/relplan_internal.h"

enum {
    FRACTION_MOST_LEN = 2
};

static const char relplan_digits[] = "0123456789";

static bool digits_only(core_str_t text) {
    for (size_t place = 0; place < text.len; place++) {
        if (text.ptr[place] == '\0' || strchr(relplan_digits, text.ptr[place]) == NULL) {
            return false;
        }
    }
    return text.len > 0u;
}

bool relplan_whole(core_str_t text, uint64_t least, uint64_t most, uint32_t *into) {
    uint64_t parsed = 0;
    if (text.len > 1u && text.ptr[0] == '0') {
        return false;
    }
    if (!core_parse_u64(text, &parsed) || parsed < least || parsed > most) {
        return false;
    }
    return core_narrow_u32(parsed, into);
}

static bool fraction_value(core_str_t fraction, uint32_t *into) {
    uint64_t parsed = 0;
    if (fraction.len == 0u || fraction.len > FRACTION_MOST_LEN || !digits_only(fraction)) {
        return false;
    }
    if (!core_parse_u64(fraction, &parsed)) {
        return false;
    }
    if (fraction.len == 1u) {
        parsed *= RELPLAN_TEN;
    }
    return core_narrow_u32(parsed, into);
}

bool relplan_hundredths(core_str_t text, uint32_t least, uint32_t most, uint32_t *into) {
    core_str_t head;
    core_str_t tail;
    uint32_t high = 0;
    uint32_t low = 0;
    bool has_dot = core_str_split_once(text, core_str_from_cstr("."), &head, &tail);
    if (!relplan_whole(head, 0u, most / RELPLAN_HUNDRED, &high)) {
        return false;
    }
    if (has_dot && !fraction_value(tail, &low)) {
        return false;
    }
    uint32_t value = high * RELPLAN_HUNDRED + low;
    if (value < least || value > most) {
        return false;
    }
    *into = value;
    return true;
}
