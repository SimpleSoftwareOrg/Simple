#ifndef APPS_CLUB_EXCHANGE_TESTS_STATES_KIT_H
#define APPS_CLUB_EXCHANGE_TESTS_STATES_KIT_H

#include <stdbool.h>
#include <stdint.h>

#include "apps/club/exchange/tests/states_tools.h"

typedef enum { STATES_BEFORE = 0, STATES_CLUB, STATES_APPLICATIONS } states_application;

typedef struct states_seen {
    uint32_t instances;
    uint64_t bytes;
    const char *differs;
    bool same_file;
} states_seen;

__attribute__((warn_unused_result)) const char *states_both_ways(states_application from, states_application into);
__attribute__((warn_unused_result)) const char *states_both_ways_with(states_change change, states_application from,
                                                                      states_application into);
__attribute__((warn_unused_result)) states_seen states_compare(states_application which);
__attribute__((warn_unused_result)) const void *states_kept_of_front(states_application which, const char *module);
void states_flip(states_application which, const char *module);

#endif
