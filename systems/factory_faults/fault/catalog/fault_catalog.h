#ifndef SYSTEMS_FACTORY_FAULTS_FAULT_CATALOG_FAULT_CATALOG_H
#define SYSTEMS_FACTORY_FAULTS_FAULT_CATALOG_FAULT_CATALOG_H

#include "lib/rt/evdecl/evdecl.h"
#include "systems/factory_faults/fault/catalog/fault_records.h"

enum {
    FAULT_SCOPE = 1,
    FAULT_EVENT_OPENED = FAULT_SCOPE * EV_SCOPE_KINDS + 0,
    FAULT_EVENT_REFUSED = FAULT_SCOPE * EV_SCOPE_KINDS + 1,
    FAULT_EVENT_KINDED = FAULT_SCOPE * EV_SCOPE_KINDS + 2,
    FAULT_EVENT_ANSWERED = FAULT_SCOPE * EV_SCOPE_KINDS + 3,
    FAULT_EVENT_PROVEN = FAULT_SCOPE * EV_SCOPE_KINDS + 4,
    FAULT_EVENT_EXCUSE_WANTED = FAULT_SCOPE * EV_SCOPE_KINDS + 5,
    FAULT_EVENT_EXCUSED = FAULT_SCOPE * EV_SCOPE_KINDS + 6,
    FAULT_EVENT_CONTROL_WANTED = FAULT_SCOPE * EV_SCOPE_KINDS + 7,
    FAULT_EVENT_SWEEP_WANTED = FAULT_SCOPE * EV_SCOPE_KINDS + 8,
    FAULT_EVENT_WORK_CLOSED = FAULT_SCOPE * EV_SCOPE_KINDS + 9,
    FAULT_EVENT_WISH_LOST = FAULT_SCOPE * EV_SCOPE_KINDS + 10,
    FAULT_EVENT_EXCUSE_LOST = FAULT_SCOPE * EV_SCOPE_KINDS + 11,
    FAULT_EVENT_WORK_UNDONE = FAULT_SCOPE * EV_SCOPE_KINDS + 12,
    FAULT_EVENT_CLOSED = FAULT_SCOPE * EV_SCOPE_KINDS + 13,
    FAULT_EVENT_OPENED_AGAIN = FAULT_SCOPE * EV_SCOPE_KINDS + 14,
    FAULT_EVENT_GUARD_FAILED = FAULT_SCOPE * EV_SCOPE_KINDS + 15,
    FAULT_EVENT_CALL_ASKED = FAULT_SCOPE * EV_SCOPE_KINDS + 16,
    FAULT_EVENT_CALL_REPLY = FAULT_SCOPE * EV_SCOPE_KINDS + 17,
    FAULT_EVENT_DECLARE_ROW = FAULT_SCOPE * EV_SCOPE_KINDS + 18,
    FAULT_EVENT_CALLER_ASK = FAULT_SCOPE * EV_SCOPE_KINDS + 19,
    FAULT_EVENT_CALLER_KNOWN = FAULT_SCOPE * EV_SCOPE_KINDS + 20,
    FAULT_EVENT_CALLER_REFUSED = FAULT_SCOPE * EV_SCOPE_KINDS + 21,
    FAULT_EVENT_CLOCK_TICK = FAULT_SCOPE * EV_SCOPE_KINDS + 22,
    FAULT_EVENT_CLOCK_WAKE = FAULT_SCOPE * EV_SCOPE_KINDS + 23,
    FAULT_EVENT_IO_BLOB_PART = FAULT_SCOPE * EV_SCOPE_KINDS + 24,
    FAULT_EVENT_IO_BLOB_CLOSE = FAULT_SCOPE * EV_SCOPE_KINDS + 25,
    FAULT_EVENT_IO_BLOB_STORED = FAULT_SCOPE * EV_SCOPE_KINDS + 26
};

extern const ev_entry fault_opened_entry;
extern const ev_entry fault_refused_entry;
extern const ev_entry fault_kinded_entry;
extern const ev_entry fault_answered_entry;
extern const ev_entry fault_proven_entry;
extern const ev_entry fault_excuse_wanted_entry;
extern const ev_entry fault_excused_entry;
extern const ev_entry fault_control_wanted_entry;
extern const ev_entry fault_sweep_wanted_entry;
extern const ev_entry fault_work_closed_entry;
extern const ev_entry fault_wish_lost_entry;
extern const ev_entry fault_excuse_lost_entry;
extern const ev_entry fault_work_undone_entry;
extern const ev_entry fault_closed_entry;
extern const ev_entry fault_opened_again_entry;
extern const ev_entry fault_guard_failed_entry;
extern const ev_catalog fault_catalog;

#endif
