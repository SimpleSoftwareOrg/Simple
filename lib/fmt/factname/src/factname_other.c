#include <stdbool.h>
#include <stdint.h>
#include <string.h>

#include "lib/fmt/factname/src/factname_internal.h"
#include "lib/fmt/sha256/sha256.h"

static factname_part first_other(const factname_values *left, const factname_values *right) {
    for (factname_part part = FACTNAME_CLUSTER; part < FACTNAME_PARTS; part++) {
        if (left->part[part] != right->part[part]) return part;
        if (part == FACTNAME_LINE && left->line != right->line) return FACTNAME_LINE;
    }
    return FACTNAME_SAME;
}

factname_part factname_event_other(const factname_event *left, const factname_event *right) {
    const factname_values first = factname_event_values(left);
    const factname_values second = factname_event_values(right);
    return first_other(&first, &second);
}

factname_part factname_run_other(const factname_run *left, const factname_run *right) {
    const factname_values first = factname_run_values(left);
    const factname_values second = factname_run_values(right);
    return first_other(&first, &second);
}

bool factname_key(core_str_t name, uint8_t key[FACTNAME_KEY_BYTES]) {
    factname_run run;
    memset(key, 0, FACTNAME_KEY_BYTES);
    if (!factname_event_read(name, &run.event) && !factname_run_read(name, &run)) return false;
    return sha256_of(name.ptr, name.len, key);
}
