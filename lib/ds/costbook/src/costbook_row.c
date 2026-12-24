#include <stddef.h>
#include <stdint.h>
#include <string.h>

#include "lib/ds/costbook/costbook.h"
#include "lib/ds/costbook/src/costbook_internal.h"

enum { HASH_SHIFT = 32 };

static const uint64_t golden_ratio = 0x9E3779B97F4A7C15u;

_Static_assert(sizeof(costbook_figures) == sizeof(demand), "a demand is nine figures");
_Static_assert(offsetof(demand, processor_ms) == COSTBOOK_PROCESSOR * sizeof(uint32_t), "processor time is figure 1");
_Static_assert(offsetof(demand, memory_kib) == COSTBOOK_MEMORY * sizeof(uint32_t), "memory is figure 2");
_Static_assert(offsetof(demand, space_kib) == COSTBOOK_SPACE * sizeof(uint32_t), "disk space is figure 3");
_Static_assert(offsetof(demand, disk_operations) == COSTBOOK_DISK_OPERATIONS * sizeof(uint32_t), "operations are figure 4");
_Static_assert(offsetof(demand, disk_kib) == COSTBOOK_DISK_SIZE * sizeof(uint32_t), "disk KiB is figure 5");
_Static_assert(offsetof(demand, network_kib) == COSTBOOK_NETWORK * sizeof(uint32_t), "network is figure 6");
_Static_assert(offsetof(demand, safe_memory_kib) == COSTBOOK_SAFE_MEMORY * sizeof(uint32_t), "safe memory is figure 7");

costbook_figures costbook_figures_of(const demand *job) {
    costbook_figures figures;
    memcpy(&figures, job, sizeof figures);
    return figures;
}

uint32_t costbook_slots(uint32_t capacity) {
    return capacity < COSTBOOK_SLOTS ? capacity : COSTBOOK_SLOTS;
}

uint32_t costbook_slot(costbook_key key, uint32_t step, uint32_t capacity) {
    uint64_t hash = ((key.number + key.type) * golden_ratio) >> HASH_SHIFT;
    return (hash + step) % capacity;
}

const costbook_row *costbook_find(const costbook_row *rows, uint32_t capacity, costbook_key key) {
    for (uint32_t step = 0; step < costbook_slots(capacity); step++) {
        const costbook_row *row = &rows[costbook_slot(key, step, capacity)];
        if (row->type == key.type && row->key == key.number) return row;
    }
    return NULL;
}
