#ifndef LIB_RT_EVTEST_TESTS_WIDE_H
#define LIB_RT_EVTEST_TESTS_WIDE_H

#include <stdbool.h>
#include <stdint.h>

#include "lib/rt/evcontract/evcontract.h"
#include "lib/rt/evstep/evstep.h"
#include "lib/rt/evtest/evtest.h"

enum {
    WIDE_GO = EV_SCOPE_KINDS,
    WIDE_PAGE = 4096,
    WIDE_PAGES = 300,
    WIDE_BYTES = WIDE_PAGES * WIDE_PAGE + 40,
    WIDE_KEPT_BYTES = 64
};

typedef enum { WIDE_OWN = 0, WIDE_NEAR, WIDE_FAR, WIDE_STATES } wide_place;

typedef enum { WIDE_REST = 0, WIDE_BY_HANDLER, WIDE_BY_FOLD, WIDE_AND_BACK, WIDE_HIGH = WIDE_AND_BACK } wide_act;

typedef struct wide_order {
    uint32_t act;
    uint32_t place;
    uint32_t offset;
    uint32_t value;
} wide_order;

typedef struct wide_state {
    _Alignas(8) unsigned char bytes[WIDE_BYTES];
} wide_state;

extern wide_state evtest_wide_states[WIDE_STATES];

bool evtest_wide_open(evtest_kit *kit);
bool evtest_wide_open_on(evtest_kit *kit, void *near_state);
evtest_rc evtest_wide_deliver(evtest_kit *kit, const wide_order *order);
evtest_rc evtest_wide_step(evtest_kit *kit, const wide_order *order);
bool evtest_wide_pair_open(void);
evstep_rc evtest_wide_pair_step(const wide_order *order, bool helped, evstep_result *result);
bool evtest_wide_knows(void);
bool evtest_wide_unused(const unsigned char *place);

#endif
