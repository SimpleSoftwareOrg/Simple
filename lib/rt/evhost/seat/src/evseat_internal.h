#ifndef LIB_RT_EVHOST_SEAT_SRC_EVSEAT_INTERNAL_H
#define LIB_RT_EVHOST_SEAT_SRC_EVSEAT_INTERNAL_H

#include "lib/rt/evhost/seat/evseat.h"

typedef struct evseat_size {
    uint64_t needed;
    uint64_t room;
} evseat_size;

__attribute__((warn_unused_result)) evseat_rc evseat_fail(evseat_report *report, evseat_rc result, uint16_t system);
__attribute__((warn_unused_result)) evseat_rc evseat_fits(evseat_report *report, evseat_rc result, evseat_size size);
__attribute__((warn_unused_result)) evseat_rc evseat_whole(evseat *seat, evseat_report *report);
__attribute__((warn_unused_result)) evseat_rc evseat_rest(evseat *seat, evseat_report *report);

#endif
