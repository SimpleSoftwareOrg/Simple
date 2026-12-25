#include "lib/ds/checkfigures/tests/checkfigures_kit.h"

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>
#include <string.h>

#include "lib/ds/checkfigures/checkfigures.h"

enum { GUARD_BYTE = 0xA5, ALL_ROWS = CHECKFIGURES_KIT_ROWS + 2 };

static checkfigures_row g_rows[ALL_ROWS];
static checkfigures_row g_before[ALL_ROWS];
static uint32_t g_capacity;

checkfigures_row *checkfigures_kit_begin(uint32_t capacity) {
    memset(g_rows, GUARD_BYTE, sizeof g_rows);
    memset(g_rows + 1, 0, capacity * sizeof g_rows[0]);
    g_capacity = capacity;
    return g_rows + 1;
}

checkfigures_totals checkfigures_kit_month(void) {
    return (checkfigures_totals){.check = CHECKFIGURES_KIT_CHECK,
                                 .version = CHECKFIGURES_KIT_VERSION,
                                 .processor_ms = UINT64_C(5000000000),
                                 .wait_ms = UINT64_C(6000000000),
                                 .corner = CHECKFIGURES_KIT_CORNER,
                                 .runs = 400,
                                 .reds = 60,
                                 .catches = 30,
                                 .false_alarms = 20,
                                 .unsteady = 7,
                                 .left_out = 11,
                                 .first_day = 100,
                                 .last_day = 130,
                                 .wait_timed = 390,
                                 .cpu_timed = 380,
                                 .series = 3};
}

checkfigures_rc checkfigures_kit_put(const checkfigures_totals *totals) {
    return checkfigures_put(g_rows + 1, g_capacity, totals);
}

checkfigures_rc checkfigures_kit_put_check(uint64_t check, uint32_t corner) {
    checkfigures_totals totals = checkfigures_kit_month();
    totals.check = check;
    totals.corner = corner;
    return checkfigures_kit_put(&totals);
}

checkfigures_rc checkfigures_kit_miss(void) {
    return checkfigures_miss(g_rows + 1, g_capacity, CHECKFIGURES_KIT_CHECK, CHECKFIGURES_KIT_CORNER);
}

checkfigures_rc checkfigures_kit_back(void) {
    return checkfigures_back(g_rows + 1, g_capacity, CHECKFIGURES_KIT_CHECK, CHECKFIGURES_KIT_CORNER);
}

checkfigures_rc checkfigures_kit_leave(uint64_t check) {
    return checkfigures_leave(g_rows + 1, g_capacity, check);
}

checkfigures_row checkfigures_kit_row(uint64_t check, uint32_t corner) {
    const checkfigures_row *row = checkfigures_find(g_rows + 1, g_capacity, check, corner);
    return row == NULL ? (checkfigures_row){0} : *row;
}

checkfigures_row checkfigures_kit_look(void) {
    return checkfigures_kit_row(CHECKFIGURES_KIT_CHECK, CHECKFIGURES_KIT_CORNER);
}

void checkfigures_kit_remember(void) {
    memcpy(g_before, g_rows, sizeof g_before);
}

bool checkfigures_kit_unchanged(void) {
    return memcmp(g_before, g_rows, sizeof g_before) == 0;
}

bool checkfigures_kit_outside_untouched(void) {
    static checkfigures_row guard;
    memset(&guard, GUARD_BYTE, sizeof guard);
    for (uint32_t index = g_capacity + 1; index < ALL_ROWS; index++) {
        if (memcmp(&g_rows[index], &guard, sizeof guard) != 0) return false;
    }
    return memcmp(&g_rows[0], &guard, sizeof guard) == 0;
}
