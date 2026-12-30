#ifndef LIB_SIM_FLEETSIM_TESTS_FLEETKIT_APP_H
#define LIB_SIM_FLEETSIM_TESTS_FLEETKIT_APP_H

#include <stdbool.h>
#include <stdint.h>

#include "lib/mod/nodework/catalog/nodebook_book.h"
#include "lib/sim/fleetsim/fleetsim.h"

enum {
    FLEETKIT_REPORT = EV_SCOPE_KINDS,
    FLEETKIT_WANT,
    FLEETKIT_REFUSED,
    FLEETKIT_BEAT,
    FLEETKIT_JOB_WANTED,
    FLEETKIT_NODE_CHANGED,
    FLEETKIT_LOOK,
    FLEETKIT_PLACED,
    FLEETKIT_ENDED,
    FLEETKIT_NOT_STARTED,
    FLEETKIT_JOB_DROPPED
};

void fleetkit_app_place_with(const ev_module *placement_module);
__attribute__((warn_unused_result)) evhost_config fleetkit_app_config(uint32_t cluster, uint32_t inbox_inputs);
__attribute__((warn_unused_result)) fleetsim_kinds fleetkit_app_kinds(void);
__attribute__((warn_unused_result)) const nodebook_state *fleetkit_app_book(void);
__attribute__((warn_unused_result)) bool fleetkit_app_folds_same(ports_kfs_t files);

#endif
