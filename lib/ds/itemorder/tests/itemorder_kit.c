#include "lib/ds/itemorder/tests/itemorder_kit.h"

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>
#include <string.h>

#include "lib/ds/itemorder/itemorder.h"

static bool g_given[ITEMORDER_KIT_ROWS_MOST];

itemorder_row itemorder_kit_row(uint64_t number) {
    return (itemorder_row){.number = number, .tree = number, .age_ms = 1000, .last_level = true, .design_read = true};
}

itemorder_row itemorder_kit_part(uint64_t number) {
    itemorder_row row = itemorder_kit_row(number);
    row.tree = 1;
    row.stage = ITEMORDER_BUILDING;
    return row;
}

uint64_t itemorder_kit_next(const itemorder_row *rows, uint32_t count, const bool *taken) {
    const itemorder_row *row = itemorder_next(rows, count, taken);
    return row == NULL ? 0 : row->number;
}

uint32_t itemorder_kit_all(const itemorder_row *rows, uint32_t count, uint64_t *numbers) {
    uint32_t found = 0;
    memset(g_given, 0, sizeof g_given);
    while (found < count) {
        const itemorder_row *row = itemorder_next(rows, count, g_given);
        if (row == NULL) break;
        g_given[row - rows] = true;
        numbers[found] = row->number;
        found++;
    }
    return found;
}
