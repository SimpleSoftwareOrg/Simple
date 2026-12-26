#include <stdbool.h>
#include <stdint.h>

#include "lib/fmt/factname/src/factname_internal.h"

enum { DECIMAL = 10, HEXADECIMAL = 16 };

const factname_row factname_rows[FACTNAME_PARTS] = {
    [FACTNAME_CLUSTER] = {"c", 1, UINT32_MAX, DECIMAL},
    [FACTNAME_LIST] = {".l", 1, UINT32_MAX, DECIMAL},
    [FACTNAME_WRITER] = {".w", 0, UINT32_MAX, DECIMAL},
    [FACTNAME_SYSTEM] = {".s", 1, UINT16_MAX, DECIMAL},
    [FACTNAME_NUMBER] = {".", 1, UINT64_MAX, DECIMAL},
    [FACTNAME_PROJECT] = {"@p", 1, UINT32_MAX, DECIMAL},
    [FACTNAME_LINE] = {".change", 1, UINT64_MAX, DECIMAL},
    [FACTNAME_MACHINE] = {".m", 0, UINT16_MAX, DECIMAL},
    [FACTNAME_BOOT] = {".b", 0, UINT64_MAX, HEXADECIMAL},
};

static bool within(uint32_t part, uint64_t value) {
    return value >= factname_rows[part].least && value <= factname_rows[part].most;
}

static bool line_sound(const factname_values *values) {
    uint64_t change = values->part[FACTNAME_LINE];
    if (values->line == FACTNAME_CHANGE) return within(FACTNAME_LINE, change);
    return (values->line == FACTNAME_LATEST || values->line == FACTNAME_GOOD) && change == 0u;
}

bool factname_sound(const factname_values *values, factname_part last) {
    for (uint32_t part = FACTNAME_CLUSTER; part <= (uint32_t)last; part++) {
        bool sound = part == FACTNAME_LINE ? line_sound(values) : within(part, values->part[part]);
        if (!sound) return false;
    }
    return true;
}

factname_values factname_event_values(const factname_event *event) {
    return (factname_values){.part = {[FACTNAME_CLUSTER] = event->cluster,
                                      [FACTNAME_LIST] = event->list,
                                      [FACTNAME_WRITER] = event->writer,
                                      [FACTNAME_SYSTEM] = event->system,
                                      [FACTNAME_NUMBER] = event->number}};
}

factname_values factname_run_values(const factname_run *run) {
    factname_values values = factname_event_values(&run->event);
    values.part[FACTNAME_PROJECT] = run->project;
    values.part[FACTNAME_LINE] = run->change;
    values.part[FACTNAME_MACHINE] = run->machine;
    values.part[FACTNAME_BOOT] = run->boot;
    values.line = run->line;
    return values;
}
