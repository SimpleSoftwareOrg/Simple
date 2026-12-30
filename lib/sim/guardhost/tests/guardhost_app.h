#ifndef LIB_SIM_GUARDHOST_TESTS_GUARDHOST_APP_H
#define LIB_SIM_GUARDHOST_TESTS_GUARDHOST_APP_H

#include <stdbool.h>
#include <stdint.h>

#include "lib/mod/stepguard/stepguard.h"
#include "lib/rt/evdecl/evdecl.h"

enum {
    GUARDHOST_MANY = EV_SCOPE_KINDS,
    GUARDHOST_QUIET,
    GUARDHOST_TICK,
    GUARDHOST_WAKE,
    GUARDHOST_ASK,
    GUARDHOST_REFUSER = 1,
    GUARDHOST_STEP_BYTES = 4096,
    GUARDHOST_INBOX_INPUTS = 16
};

typedef struct guardhost_ask {
    uint64_t number;
} guardhost_ask;

extern const ev_application guardhost_application;
extern stepguard_state guardhost_guard;

void guardhost_refuse_ticks(bool refuse);

#endif
