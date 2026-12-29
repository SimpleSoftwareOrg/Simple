#ifndef LIB_DS_ROOMRULE_TESTS_ROOMRULE_KIT_H
#define LIB_DS_ROOMRULE_TESTS_ROOMRULE_KIT_H

#include <stdbool.h>
#include <stdint.h>

#include "lib/ds/roomrule/roomrule.h"

typedef struct roomrule_sample {
    uint64_t at_ms;
    uint32_t disk_wait_milli;
} roomrule_sample;

__attribute__((warn_unused_result)) demand_claim roomrule_same_claim(uint32_t figure);
__attribute__((warn_unused_result)) roomrule_machine roomrule_plain_machine(void);
__attribute__((warn_unused_result)) bool roomrule_plain_closed(const roomrule_sample *samples, uint32_t count);
__attribute__((warn_unused_result)) bool roomrule_plain_agrees(const roomrule_machine *machine, bool closed, const roomrule_answer *answer);
__attribute__((warn_unused_result)) roomrule_reason roomrule_plain_lets(const roomrule_machine *machine, bool closed, const roomrule_start *start);
__attribute__((warn_unused_result)) bool roomrule_plain_limits_hold(const roomrule_machine *machine);

#endif
