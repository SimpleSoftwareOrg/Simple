#ifndef LIB_RT_EVGRAFT_TESTS_EVGRAFT_DEMO_TWIN_H
#define LIB_RT_EVGRAFT_TESTS_EVGRAFT_DEMO_TWIN_H

#include "lib/rt/evdecl/evdecl.h"
#include "lib/rt/evgraft/evgraft_export.h"
#include "lib/rt/evgraft/tests/evgraft_demo_app.h"

typedef struct evgraft_twin_data {
    ev_field ask_fields[2];
    ev_field wait_fields[1];
    ev_field answer_fields[2];
    ev_field add_fields[2];
    ev_field added_fields[2];
    ev_field refused_fields[3];
    ev_field roll_fields[3];
    ev_entry ask_entry;
    ev_entry waiting_entry;
    ev_entry answer_entry;
    ev_entry roll_entry;
    ev_entry add_entry;
    ev_entry added_entry;
    ev_entry refused_entry;
    const ev_entry *roll_entries[1];
    ev_catalog roll_lib;
    const ev_catalog *listed_roll[1];
    const ev_entry *desk_entries[4];
    ev_catalog desk_catalog;
    const ev_entry *foreign_entries[3];
    ev_catalog foreign_catalog;
    const ev_entry *desk_slots[7];
    ev_emit desk_ask_emits[2];
    ev_emit desk_added_emits[1];
    ev_handler desk_handlers[2];
    ev_fold desk_folds[4];
    ev_selector desk_selectors[1];
    ev_read desk_reads[1];
    ev_module desk_module;
    const ev_entry *roll_slots[1];
    ev_fold roll_folds[1];
    ev_selector roll_selectors[1];
    ev_module roll_module;
    ev_fold book_folds[1];
    ev_selector book_selectors[1];
    ev_module book_module;
    unsigned char roll_initial[GRAFT_ROLL_STATE_BYTES];
    ev_bind kiosk_roll_binds[1];
    ev_instance kiosk_instances[2];
    ev_instance kiosk_shared[1];
    ev_subsystem kiosk_subs[1];
    ev_kind_ref kiosk_inputs[1];
    ev_kind_ref kiosk_outlets[1];
    ev_system kiosk;
} evgraft_twin_data;

typedef struct evgraft_twin_grown {
    evgraft_twin_data base;
    ev_field extra_fields[3];
    ev_field extra_tail_fields[1];
    ev_entry extra_entry;
    const ev_entry *entries[5];
} evgraft_twin_grown;

extern const evgraft_twin_data evgraft_twin_bundle;
extern const evgraft_export evgraft_twin_export;

void evgraft_twin_copy(evgraft_twin_data *dst);
void evgraft_twin_grow(evgraft_twin_grown *dst);

#endif
