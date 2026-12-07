#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#include "lib/rt/evstep/src/evstep_internal.h"

void evstep_carry_take(evstep_work *work) {
    const evstep_carry *carry = work->engine->carry;
    if (carry == NULL || !carry->known || !work->engine->check_states) return;
    work->guard.total = carry->total;
    work->guard.total_known = true;
}

void evstep_carry_keep(evstep_work *work) {
    evstep_carry *carry = work->engine->carry;
    if (carry == NULL) return;
    carry->known = work->fault.reason == EV_REFUSED_NONE && work->guard.total_known;
    carry->total = carry->known ? work->guard.total : 0;
}
