#include <stdbool.h>
#include <stdint.h>

#include "systems/factory_crew/work/limits/src/limits_glue.h"

typedef struct known_name {
    const char *text;
    limits_name name;
} known_name;

static const known_name names[] = {
    {"five_hour", {CREW_ANTHROPIC, CREW_WINDOW_HOURS, CREW_LIMIT_WHOLE_ACCOUNT}},
    {"seven_day", {CREW_ANTHROPIC, CREW_WINDOW_WEEK, CREW_LIMIT_WHOLE_ACCOUNT}},
    {"seven_day_overage_included", {CREW_ANTHROPIC, CREW_WINDOW_WEEK, CREW_LIMIT_ANTHROPIC_OVERAGE}},
    {"gemini-5h", {CREW_GOOGLE, CREW_WINDOW_HOURS, CREW_LIMIT_GOOGLE_GEMINI}},
    {"gemini-weekly", {CREW_GOOGLE, CREW_WINDOW_WEEK, CREW_LIMIT_GOOGLE_GEMINI}},
    {"3p-5h", {CREW_GOOGLE, CREW_WINDOW_HOURS, CREW_LIMIT_GOOGLE_OTHERS}},
    {"3p-weekly", {CREW_GOOGLE, CREW_WINDOW_WEEK, CREW_LIMIT_GOOGLE_OTHERS}},
};

bool limits_name_of(uint8_t vendor, core_str_t text, limits_name *name) {
    for (uint32_t index = 0; index < sizeof names / sizeof names[0]; index++) {
        if (names[index].name.vendor != vendor || !core_str_eq(text, core_str_from_cstr(names[index].text))) continue;
        *name = names[index].name;
        return true;
    }
    return false;
}

bool limits_has_whole(uint8_t vendor) {
    bool has_names = false;
    for (uint32_t index = 0; index < sizeof names / sizeof names[0]; index++) {
        if (names[index].name.vendor != vendor) continue;
        if (names[index].name.group == CREW_LIMIT_WHOLE_ACCOUNT) return true;
        has_names = true;
    }
    return !has_names;
}
