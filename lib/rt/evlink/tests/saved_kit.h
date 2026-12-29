#ifndef LIB_RT_EVLINK_TESTS_SAVED_KIT_H
#define LIB_RT_EVLINK_TESTS_SAVED_KIT_H

#include <stdbool.h>
#include <stdint.h>

#include "lib/rt/evlink/evlink.h"
#include "lib/rt/evplan/evplan.h"
#include "lib/rt/rawfile/rawfile.h"

typedef struct evlink_saved_next {
    uint16_t target;
    uint16_t kind;
    uint64_t offset;
} evlink_saved_next;

__attribute__((warn_unused_result)) bool evlink_saved_fresh(evlink *links, const evplan *plan, const rawfile *file);
__attribute__((warn_unused_result)) bool evlink_saved_apply(evlink *links, uint64_t from, uint64_t until);
__attribute__((warn_unused_result)) bool evlink_saved_same(const evlink *left, const evlink *right);
__attribute__((warn_unused_result)) uint32_t evlink_saved_pending(evlink *links, evlink_saved_next *list, uint32_t cap);

#endif
