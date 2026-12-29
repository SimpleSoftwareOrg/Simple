#ifndef LIB_RT_EVPLAN_SRC_EVPLAN_INTERNAL_H
#define LIB_RT_EVPLAN_SRC_EVPLAN_INTERNAL_H

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#include "lib/rt/evdecl/evdecl.h"
#include "lib/rt/evplan/evplan.h"
#include "lib/rt/evwire/evwire.h"

enum {
    EVPLAN_REFERENCE_BYTES = 72,
    EVPLAN_RECEIVED_EXTRA = EV_RECORD_RECEIVED_OVERHEAD - EV_RECORD_EVENT_OVERHEAD,
    EVPLAN_ROUTED_REFUSAL = EV_RECORD_RECEIVED_OVERHEAD + sizeof(ev_step_refused),
    EVPLAN_NAME_BYTES = EV_MAX_NAME_BYTES + 1,
    EVPLAN_SEATS = EV_MAX_SUBSYSTEMS * EV_MAX_INSTANCES + EV_MAX_SHARED
};

typedef enum { EVPLAN_REF_HANDLER = 0, EVPLAN_REF_FOLD, EVPLAN_REF_TARGET } evplan_ref_form;

typedef struct evplan_seat {
    const ev_system *system;
    const ev_instance *instance;
    evwire_place place;
    uint16_t scope;
} evplan_seat;

typedef struct evplan_work {
    evplan *plan;
    bool placing;
    bool broken;
} evplan_work;

typedef struct evplan_fault {
    uint16_t system;
    uint16_t subsystem;
    uint16_t instance;
    uint16_t kind;
    uint16_t other;
    uint64_t bytes;
    uint64_t limit;
} evplan_fault;

typedef struct evplan_query {
    const char *name;
    uint16_t subsystem;
    bool any_subsystem;
} evplan_query;

typedef struct evplan_call {
    const evplan_instance *instance;
    const ev_handler *handler;
} evplan_call;

__attribute__((warn_unused_result)) uint16_t evplan_listed(const void *list, uint16_t count, uint16_t cap);
__attribute__((warn_unused_result)) const ev_system *evplan_system_decl(const ev_application *application, uint16_t system);
__attribute__((warn_unused_result)) const ev_catalog *evplan_scope_catalog(const ev_system *system, uint16_t scope);
__attribute__((warn_unused_result)) uint16_t evplan_seat_count(const ev_system *system);
__attribute__((warn_unused_result)) bool evplan_seat_at(const ev_application *application, uint16_t system, uint16_t number, evplan_seat *seat);
__attribute__((warn_unused_result)) bool evplan_same_name(const char *left, const char *right);

void evplan_primaries(const ev_application *application, const evplan_seat *seat, uint16_t *primary);
__attribute__((warn_unused_result)) uint16_t evplan_row_kind(const ev_instance *decl, const uint16_t *primary, uint16_t kind, uint16_t nth);
__attribute__((warn_unused_result)) uint16_t evplan_emit_kind(const uint16_t *primary, uint16_t kind);
__attribute__((warn_unused_result)) uint32_t evplan_row_kinds(const ev_instance *decl, const uint16_t *primary, uint16_t kind);

__attribute__((warn_unused_result)) const evplan_system *evplan_system_row(const evplan *plan, uint16_t system);
__attribute__((warn_unused_result)) evplan_kind *evplan_kind_row(const evplan *plan, uint16_t system, uint16_t kind);
__attribute__((warn_unused_result)) evplan_instance *evplan_instance_row(const evplan *plan, uint16_t system, uint16_t number);
__attribute__((warn_unused_result)) uint32_t evplan_system_rows(const evplan_system *system);
__attribute__((warn_unused_result)) uint16_t evplan_kind_at_row(const evplan_system *system, uint32_t row);
__attribute__((warn_unused_result)) uint32_t evplan_refs_used(const evplan *plan);
__attribute__((warn_unused_result)) evplan_call evplan_call_at(const evplan *plan, uint16_t system, uint32_t ref);
__attribute__((warn_unused_result)) const void *evplan_part(const evplan *plan, uint16_t system, uint16_t selector, uint32_t *bytes);
__attribute__((warn_unused_result)) uint16_t evplan_selector_find(const evplan *plan, uint16_t system, const evplan_query *query, uint16_t *matches);
void evplan_clear_all(const evplan *plan);

__attribute__((warn_unused_result)) uint64_t evplan_add(uint64_t left, uint64_t right);
__attribute__((warn_unused_result)) uint64_t evplan_times(uint64_t count, uint64_t bytes);
__attribute__((warn_unused_result)) uint64_t evplan_record_bytes(const ev_entry *entry);

void evplan_fault_clear(evplan_fault *fault);
void evplan_report(evwire_report *report, evwire_finding finding, const evplan_fault *fault);

__attribute__((warn_unused_result)) bool evplan_states_meet(const evplan_instance *left, const evplan_instance *right);
__attribute__((warn_unused_result)) evplan_rc evplan_state_shared(const ev_application *application, evwire_report *report);
void evplan_fill_kinds(evplan_work *work);
void evplan_fill_instances(evplan_work *work);
void evplan_fill_flags(evplan_work *work);
void evplan_mark_host_only(evplan_work *work, uint16_t system, const uint16_t *kinds, uint16_t count);
void evplan_fill_refs(evplan_work *work);
__attribute__((warn_unused_result)) evplan_rc evplan_link_rules(const evplan *plan, evwire_report *report);
__attribute__((warn_unused_result)) bool evplan_resolve_bounds(const evplan *plan, evwire_report *report);
__attribute__((warn_unused_result)) bool evplan_check_budgets(const evplan *plan, evwire_report *report);
__attribute__((warn_unused_result)) bool evplan_check_inboxes(const evplan *plan, evwire_report *report);

#endif
