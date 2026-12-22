#include <stddef.h>
#include <stdint.h>

#include "systems/factory_work/run/run_said/run_said.h"

uint32_t run_said_find(const run_said_table *table, uint64_t run_id) {
    if (table == NULL || run_id == 0u) return RUN_SAID_SLOTS;
    for (uint32_t index = 0; index < RUN_SAID_SLOTS; index++) {
        if (table->slots[index].state != RUN_SAID_SLOT_FREE && table->slots[index].run_id == run_id) return index;
    }
    return RUN_SAID_SLOTS;
}

uint32_t run_said_index(const run_said_table *table, uint64_t run_id, uint8_t state) {
    uint32_t index = run_said_find(table, run_id);
    return index < RUN_SAID_SLOTS && table->slots[index].state == state ? index : RUN_SAID_SLOTS;
}

uint32_t run_said_place(const run_said_table *table) {
    uint32_t place = RUN_SAID_SLOTS;
    for (uint32_t index = 0; index < RUN_SAID_SLOTS; index++) {
        const run_said_slot *slot = &table->slots[index];
        if (slot->state == RUN_SAID_SLOT_FREE) return index;
        if (slot->state == RUN_SAID_SLOT_RUNNING) continue;
        if (place >= RUN_SAID_SLOTS || slot->run_id < table->slots[place].run_id) place = index;
    }
    return place;
}
