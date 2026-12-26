#include <stdbool.h>
#include <stdint.h>

#include "lib/ds/landbook/landbook.h"
#include "lib/ds/landbook/src/landbook_internal.h"

static uint32_t red_machines_of(const landbook_row *row) {
    uint32_t machines = 0;
    for (uint32_t index = 0; index < row->reds; index++) machines |= UINT32_C(1) << row->red_machines[index];
    return machines;
}

static uint32_t count_of(uint32_t machines) {
    uint32_t count = 0;
    for (; machines != 0; machines &= machines - 1u) count++;
    return count;
}

static uint32_t contradicted(const landbook_row *row) {
    uint32_t reds = red_machines_of(row);
    if (row->green_machines == 0) return 0;
    return count_of(row->green_machines) == 1 ? reds & ~row->green_machines : reds;
}

landbook_seen landbook_look(const landbook_row *rows, uint32_t capacity, const landbook_key *key) {
    for (uint32_t step = 0; step < landbook_slots(capacity); step++) {
        const landbook_row *row = &rows[landbook_slot(key, step, capacity)];
        if (landbook_belongs(row, key)) return (landbook_seen){row->reds, count_of(red_machines_of(row)), row->green_machines != 0};
    }
    return (landbook_seen){0};
}

bool landbook_unsteady(const landbook_row *rows, uint32_t capacity, uint32_t check) {
    for (uint32_t index = 0; index < capacity; index++) {
        if (rows[index].check == check && rows[index].reds != 0 && rows[index].green_machines != 0) return true;
    }
    return false;
}

static bool only_here(const landbook_row *rows, uint32_t capacity, uint32_t place) {
    uint32_t machine = contradicted(&rows[place]);
    for (uint32_t index = 0; index < capacity; index++) {
        uint32_t other = rows[index].check == rows[place].check ? contradicted(&rows[index]) : 0;
        if ((other & ~machine) != 0 || (other != 0 && index < place)) return false;
    }
    return true;
}

uint32_t landbook_doubts(const landbook_row *rows, uint32_t capacity, uint32_t machine) {
    uint32_t doubts = 0;
    if (machine >= LANDBOOK_MACHINES) return 0;
    for (uint32_t index = 0; index < capacity; index++) {
        if (contradicted(&rows[index]) == UINT32_C(1) << machine && only_here(rows, capacity, index)) doubts++;
    }
    return doubts;
}
