#ifndef LIB_RT_EVHOST_TESTS_SWAP_KIT_H
#define LIB_RT_EVHOST_TESTS_SWAP_KIT_H

#include <stdbool.h>
#include <stdint.h>

#include "lib/rt/evhost/evhost.h"
#include "lib/rt/evhost/tests/kit.h"

enum { SWAP_BOXES = 2, SWAP_SYSTEMS = 2, SWAP_ROUTES = 2, SWAP_HANDLERS = 3, SWAP_FOLDS = 6, SWAP_ENTRIES = 5, SWAP_EMITS = 3, SWAP_POISON = 0xA5 };

typedef struct swap_rules {
    const uint64_t *row;
} swap_rules;

typedef struct swap_state {
    desk_tally tally;
    swap_rules rules;
} swap_state;

typedef struct swap_box {
    ev_application application;
    const ev_system *systems[SWAP_SYSTEMS];
    ev_route routes[SWAP_ROUTES];
    ev_system system;
    ev_subsystem subsystem;
    ev_catalog catalog;
    const ev_entry *listed[SWAP_ENTRIES];
    ev_entry entries[SWAP_ENTRIES];
    ev_catalog foreign;
    ev_kind_ref input;
    ev_kind_ref outlets[2];
    ev_instance instance;
    ev_module module;
    ev_handler handlers[SWAP_HANDLERS];
    ev_emit emits[SWAP_HANDLERS][SWAP_EMITS];
    ev_fold folds[SWAP_FOLDS];
    ev_selector selectors[2];
    ev_read read;
    swap_state initial;
    swap_state state;
    uint64_t row;
    evhost_code codes[SWAP_SYSTEMS];
} swap_box;

extern swap_box swap_boxes[SWAP_BOXES];

void swap_kit_make(uint32_t number);
void swap_kit_turn_state(uint32_t number);
void swap_kit_break(uint32_t number);
__attribute__((warn_unused_result)) evhost_config swap_kit_config(uint32_t number);
__attribute__((warn_unused_result)) uint64_t swap_kit_reserve(const ev_application *application);
__attribute__((warn_unused_result)) evhost_swap_args swap_kit_args(uint32_t number);
__attribute__((warn_unused_result)) evhost_rc swap_kit_to(uint32_t number);

#endif
