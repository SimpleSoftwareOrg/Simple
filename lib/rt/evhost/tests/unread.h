#ifndef LIB_RT_EVHOST_TESTS_UNREAD_H
#define LIB_RT_EVHOST_TESTS_UNREAD_H

#include <stdint.h>

#include "lib/rt/evdecl/evdecl.h"
#include "lib/rt/evhost/tests/pair.h"

enum {
    UNREAD_KINDS = 20,
    UNREAD_MOST = 40,
    UNREAD_NOTE = 2 * EV_SCOPE_KINDS,
    UNREAD_ANNEX = 2,
    UNREAD_ATTIC = 3,
    UNREAD_ANNEX_OUTLETS = 3
};

extern uint32_t evhost_unread_wanted[UNREAD_KINDS];

__attribute__((warn_unused_result)) const ev_application *evhost_unread_newer(void);
__attribute__((warn_unused_result)) const ev_application *evhost_unread_wider(void);

#endif
