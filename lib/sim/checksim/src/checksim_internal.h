#ifndef LIB_SIM_CHECKSIM_SRC_CHECKSIM_INTERNAL_H
#define LIB_SIM_CHECKSIM_SRC_CHECKSIM_INTERNAL_H

#include <stdbool.h>
#include <stdint.h>

#include "lib/sim/checksim/checksim.h"

enum { CHECKSIM_CERTAIN = 1000000, CHECKSIM_PLANTED_KIND = 2, CHECKSIM_GUARD_PLACE = 18, CHECKSIM_NEW_PLACE = 19, CHECKSIM_NOTED_STATE_BITS = 8 };

typedef struct checksim_slip {
    uint32_t reds_drawn;
    uint32_t reds_before_good;
} checksim_slip;

__attribute__((warn_unused_result)) static inline bool checksim_has(uint32_t mask, uint32_t place) {
    return (mask >> place & 1u) != 0;
}

void checksim_note(checksim *sim, uint64_t value);
void checksim_lay(checksim *sim, simrng_t *random);
void checksim_edit(checksim *sim, uint32_t edit);
void checksim_good(checksim *sim);
void checksim_judge(checksim *sim, uint32_t index, checksim_slip slip);
void checksim_new_version(checksim *sim, uint32_t index);
void checksim_leaks_today(checksim *sim);

#endif
