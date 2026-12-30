#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>
#include <string.h>

#include "systems/factory_work/run/catalog/run_catalog.h"
#include "systems/factory_work/run/run_keep/run_keep.h"
#include "systems/factory_work/run/run_keep/tests/ends_once.h"

enum { ENDS_BYTES = 2097152, ENDS_KINDS = 3 };

static unsigned char ends_before[ENDS_BYTES];
static unsigned char ends_after[ENDS_BYTES];

static uint32_t ends_copy(const evtest *bench, unsigned char *into) {
    const ev_subsystem *system = bench->config.subsystem;
    uint32_t used = 0;
    for (uint32_t index = 0; index < system->instance_count; index++) {
        const ev_instance *one = &system->instances[index];
        if (one->state == NULL) continue;
        if (one->state_bytes > ENDS_BYTES - used) return 0;
        memcpy(into + used, one->state, one->state_bytes);
        if (one->module == &run_keep_module) memset(into + used + offsetof(run_table, strays), 0, sizeof(uint32_t));
        used += one->state_bytes;
    }
    return used;
}

static uint32_t ends_later(const ends_case *one, uint16_t kind) {
    uint32_t used = ends_copy(one->view(), ends_before);
    if (used == 0u) return ENDS_NOT_READY;
    if (one->end(kind) != EVTEST_OK) return ENDS_NOT_TAKEN;
    if (evtest_output_count(one->view()) != 0u) return ENDS_EMITTED;
    if (ends_copy(one->view(), ends_after) != used) return ENDS_NOT_READY;
    return memcmp(ends_before, ends_after, used) == 0 ? ENDS_ONCE : ENDS_STATE_CHANGED;
}

static uint32_t ends_first(const ends_case *one, uint16_t kind) {
    uint32_t used;
    if (!one->ready()) return ENDS_NOT_READY;
    if (one->settled) return ends_later(one, kind);
    used = ends_copy(one->view(), ends_before);
    if (used == 0u) return ENDS_NOT_READY;
    if (one->end(kind) != EVTEST_OK) return ENDS_NOT_TAKEN;
    if (ends_copy(one->view(), ends_after) != used) return ENDS_NOT_READY;
    if (evtest_output_count(one->view()) == 0u && memcmp(ends_before, ends_after, used) == 0) return ENDS_FIRST_DID_NOTHING;
    return ENDS_ONCE;
}

static uint32_t ends_in_order(const ends_case *one, const uint16_t *kinds) {
    uint32_t found = ends_first(one, kinds[0]);
    for (uint32_t index = 1; index < ENDS_KINDS && found == ENDS_ONCE; index++) found = ends_later(one, kinds[index]);
    return found;
}

uint32_t ends_once(const ends_case *one) {
    static const uint16_t lost_first[ENDS_KINDS] = {RUN_LOST, RUN_PROC_UNKNOWN, RUN_LOST};
    static const uint16_t late_first[ENDS_KINDS] = {RUN_PROC_UNKNOWN, RUN_LOST, RUN_PROC_UNKNOWN};
    uint32_t found = ends_in_order(one, lost_first);
    if (found != ENDS_ONCE) return found;
    found = ends_in_order(one, late_first);
    return found == ENDS_ONCE ? ENDS_ONCE : found + ENDS_REVERSED;
}
