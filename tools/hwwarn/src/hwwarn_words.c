#include <stdbool.h>
#include <stdint.h>

#include "tools/hwwarn/src/hwwarn_parts.h"

core_str_t hwwarn_next_line(core_str_t *rest) {
    core_str_t line;
    bool whole = core_str_split_once(*rest, core_str_from_cstr("\n"), &line, rest);
    line.len += whole ? 1u : 0u;
    return line;
}

uint32_t hwwarn_split(core_str_t line, core_str_t *words, uint32_t most) {
    core_str_t rest = line;
    uint32_t count = 0;
    bool more = true;
    while (more && count < most) {
        more = core_str_split_once(rest, core_str_from_cstr(" "), &words[count], &rest);
        if (words[count].len == 0) return 0;
        count++;
    }
    return more ? 0 : count;
}
