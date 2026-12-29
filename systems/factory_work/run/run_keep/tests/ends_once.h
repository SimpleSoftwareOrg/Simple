#ifndef SYSTEMS_FACTORY_WORK_RUN_RUN_KEEP_TESTS_ENDS_ONCE_H
#define SYSTEMS_FACTORY_WORK_RUN_RUN_KEEP_TESTS_ENDS_ONCE_H

#include <stdbool.h>
#include <stdint.h>

#include "lib/rt/evtest/evtest.h"

enum {
    ENDS_ONCE = 0,
    ENDS_NOT_READY = 1,
    ENDS_FIRST_DID_NOTHING = 2,
    ENDS_NOT_TAKEN = 3,
    ENDS_EMITTED = 4,
    ENDS_STATE_CHANGED = 5,
    ENDS_REVERSED = 10
};

typedef struct ends_case {
    bool (*ready)(void);
    evtest_rc (*end)(uint16_t kind);
    const evtest *(*view)(void);
    bool settled;
} ends_case;

__attribute__((warn_unused_result)) uint32_t ends_once(const ends_case *one);

#endif
