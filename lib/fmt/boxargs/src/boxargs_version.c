#include "lib/fmt/boxargs/boxargs.h"

#include <stdbool.h>

#include "lib/base/core/parse.h"

static bool boxargs_take_parts(core_str_t number, uint64_t *parts) {
    for (uint32_t place = 0; place < BOXARGS_VERSION_PARTS; place++) {
        core_str_t part;
        bool more = core_str_split_once(number, core_str_from_cstr("."), &part, &number);
        if (more != (place + 1u < BOXARGS_VERSION_PARTS) || !core_parse_u64(part, &parts[place])) {
            return false;
        }
    }
    return true;
}

static bool boxargs_take_version(core_str_t text, uint64_t *parts) {
    core_str_t name;
    core_str_t number;
    core_str_t rest;
    (void)core_str_split_once(text, core_str_from_cstr("\n"), &text, &rest);
    return rest.len == 0u && core_str_split_once(text, core_str_from_cstr(" "), &name, &number)
        && core_str_eq(name, core_str_from_cstr("bubblewrap")) && boxargs_take_parts(number, parts);
}

static bool boxargs_is_older(const uint64_t *found, const uint64_t *smallest) {
    uint32_t place = 0;
    while (place + 1u < BOXARGS_VERSION_PARTS && found[place] == smallest[place]) {
        place++;
    }
    return found[place] < smallest[place];
}

boxargs_refusal boxargs_version(core_str_t text, boxargs_versions *versions) {
    static const boxargs_versions nothing_found = {
        .smallest = {BOXARGS_SMALLEST_MAJOR, BOXARGS_SMALLEST_MINOR, BOXARGS_SMALLEST_PATCH},
    };
    *versions = nothing_found;
    if (!boxargs_take_version(text, versions->found)) {
        *versions = nothing_found;
        return BOXARGS_NO_VERSION;
    }
    return boxargs_is_older(versions->found, versions->smallest) ? BOXARGS_OLD_PROGRAM : BOXARGS_FINE;
}
