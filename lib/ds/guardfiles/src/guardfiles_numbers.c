#include <stdbool.h>
#include <stdint.h>

#include "lib/base/core/parse.h"
#include "lib/base/core/str.h"
#include "lib/ds/guardfiles/src/guardfiles_internal.h"

static const core_str_t is_sign = {"=", 1};

static bool split_line(core_str_t line, core_str_t *name, uint64_t *number) {
    core_str_t value;
    if (!core_str_split_once(line, is_sign, name, &value)) return false;
    *name = core_str_trim(*name);
    return name->len != 0 && core_parse_u64(core_str_trim(value), number);
}

static core_str_t name_of(guardfiles_item item) {
    core_str_t name;
    core_str_halve(guardfiles_text_of(item), is_sign, &name, NULL);
    return core_str_trim(name);
}

static uint64_t number_of(guardfiles_item item) {
    core_str_t name;
    uint64_t number = 0;
    if (!split_line(guardfiles_text_of(item), &name, &number)) return 0;
    return number;
}

void guardfiles_read_numbers(guardfiles_side *side) {
    guardfiles_row line;
    core_str_t name;
    uint64_t number;
    uint32_t place = 0;
    while (!side->broken && guardfiles_next_line(side->bytes, side->size, &place, &line)) {
        guardfiles_push(side, line);
        if (!split_line((core_str_t){side->bytes + line.at, line.size}, &name, &number)) side->broken = true;
    }
}

int32_t guardfiles_name_order(guardfiles_item left, guardfiles_item right) {
    return guardfiles_text_order(name_of(left), name_of(right));
}

guardfiles_answer guardfiles_number_pair(const guardfiles_rule *rule, guardfiles_item before, guardfiles_item after) {
    uint64_t old_number = number_of(before);
    uint64_t new_number = number_of(after);
    if (old_number == new_number) return GUARDFILES_EQUAL;
    return (new_number > old_number) == (rule->way == GUARDFILES_NUMBERS_MAX) ? GUARDFILES_LOOSER : GUARDFILES_STRICTER;
}
