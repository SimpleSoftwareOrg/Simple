#ifndef LIB_RT_EVREACH_SRC_EVREACH_INTERNAL_H
#define LIB_RT_EVREACH_SRC_EVREACH_INTERNAL_H

#include <stdbool.h>
#include <stdint.h>

#include "lib/rt/evdecl/evdecl.h"
#include "lib/rt/evwire/evwire.h"

typedef enum { EVREACH_HANDLER = 0, EVREACH_EMIT, EVREACH_FOLD } evreach_form;

typedef struct evreach_row {
    evreach_form form;
    uint16_t kind;
    uint16_t number;
} evreach_row;

typedef struct evreach_walk evreach_walk;

typedef struct evreach_visit {
    evreach_walk *walk;
} evreach_visit;

typedef enum { EVREACH_ROW_NONE = 0, EVREACH_ROW_LINK, EVREACH_ROW_EMITTED_UNCONSUMED, EVREACH_ROW_MODES } evreach_row_mode;
typedef enum { EVREACH_READ_NONE = 0, EVREACH_READ_UNKNOWN, EVREACH_READ_OUTSIDE, EVREACH_READ_SIZE, EVREACH_READ_MODES } evreach_read_mode;

typedef bool (*evreach_rule)(evreach_walk *walk);
typedef bool (*evreach_visitor)(const evreach_visit *visit);
typedef bool (*evreach_ref_rule)(evreach_walk *walk, const ev_kind_ref *ref, uint16_t index);
typedef bool (*evreach_route_rule)(evreach_walk *walk, const ev_route *route, uint16_t index);
typedef bool (*evreach_kind_test)(const evreach_walk *walk, const evreach_row *row, uint16_t kind);

struct evreach_walk {
    const ev_application *application;
    evwire_report report;
    evreach_row_mode row_mode;
    evreach_read_mode read_mode;
    const ev_instance *instance_decl;
    const ev_module *module;
    evwire_place place;
    const ev_entry *entry;
    uint16_t sought;
};

typedef struct evreach_probe {
    evreach_walk *walk;
    evreach_row row;
    bool bound;
} evreach_probe;

typedef struct evreach_detail {
    uint16_t kind;
    uint16_t other;
    uint64_t bytes;
    uint64_t limit;
} evreach_detail;

void evreach_report_clear(evwire_report *report);
void evreach_walk_start(evreach_walk *walk, const ev_application *application);
__attribute__((warn_unused_result)) bool evreach_fail(evreach_walk *walk, evwire_finding finding, uint16_t kind, uint16_t other);
__attribute__((warn_unused_result)) bool evreach_fail_detail(evreach_walk *walk, evwire_finding finding, const evreach_detail *detail);
__attribute__((warn_unused_result)) bool evreach_route_fail(evreach_walk *walk, uint16_t system, uint16_t kind, uint16_t route);

__attribute__((warn_unused_result)) bool evreach_each_instance(evreach_walk *walk, evreach_visitor visitor);
__attribute__((warn_unused_result)) bool evreach_system_instances(evreach_walk *walk, uint16_t system, evreach_visitor visitor);
__attribute__((warn_unused_result)) bool evreach_instance_rows(const evreach_visit *visit);
__attribute__((warn_unused_result)) bool evreach_each_row(evreach_walk *walk, evreach_row_mode mode);
__attribute__((warn_unused_result)) bool evreach_each_read(evreach_walk *walk, evreach_read_mode mode);
__attribute__((warn_unused_result)) bool evreach_link_row(evreach_walk *walk, const evreach_row *row);
__attribute__((warn_unused_result)) bool evreach_emitted_unconsumed(evreach_walk *walk, const evreach_row *row);
__attribute__((warn_unused_result)) bool evreach_unknown_read(evreach_walk *walk, const ev_read *read, uint16_t index);
__attribute__((warn_unused_result)) bool evreach_outside_read(evreach_walk *walk, const ev_read *read, uint16_t index);
__attribute__((warn_unused_result)) bool evreach_sized_read(evreach_walk *walk, const ev_read *read, uint16_t index);
__attribute__((warn_unused_result)) bool evreach_each_input(evreach_walk *walk, evreach_ref_rule rule);
__attribute__((warn_unused_result)) bool evreach_each_route(evreach_walk *walk, evreach_route_rule rule);

__attribute__((warn_unused_result)) const ev_system *evreach_system(const ev_application *application, uint16_t system);
__attribute__((warn_unused_result)) uint16_t evreach_system_count(const ev_application *application);
__attribute__((warn_unused_result)) uint16_t evreach_subsystem_count(const ev_system *system);
__attribute__((warn_unused_result)) uint16_t evreach_route_count(const ev_application *application);
__attribute__((warn_unused_result)) uint16_t evreach_input_count(const ev_system *system);
__attribute__((warn_unused_result)) uint16_t evreach_outlet_count(const ev_system *system);
__attribute__((warn_unused_result)) uint16_t evreach_handler_count(const ev_module *module);
__attribute__((warn_unused_result)) uint16_t evreach_emit_count(const ev_handler *handler);
__attribute__((warn_unused_result)) uint16_t evreach_selector_count(const ev_module *module);
__attribute__((warn_unused_result)) uint16_t evreach_fold_count(const ev_selector *selector);
__attribute__((warn_unused_result)) uint16_t evreach_read_count(const ev_module *module);
__attribute__((warn_unused_result)) uint16_t evreach_bind_count(const ev_instance *instance);
__attribute__((warn_unused_result)) bool evreach_same_name(const char *left, const char *right);

__attribute__((warn_unused_result)) uint16_t evreach_scope_of(uint16_t kind);
__attribute__((warn_unused_result)) uint16_t evreach_row_kind(const evreach_walk *walk, const evreach_row *row, uint16_t nth);
__attribute__((warn_unused_result)) uint16_t evreach_row_first(const evreach_walk *walk, const evreach_row *row, evreach_kind_test test);

__attribute__((warn_unused_result)) bool evreach_routed_from(const ev_application *application, uint16_t system, uint16_t kind);
__attribute__((warn_unused_result)) bool evreach_routed_into(const ev_application *application, uint16_t system, uint16_t kind);
__attribute__((warn_unused_result)) bool evreach_outlet_of(const ev_application *application, uint16_t system, uint16_t kind);
__attribute__((warn_unused_result)) bool evreach_consumed_in(const ev_application *application, uint16_t system, uint16_t kind);

__attribute__((warn_unused_result)) bool evreach_find_unknown_selector(evreach_walk *walk);
__attribute__((warn_unused_result)) bool evreach_find_read_outside(evreach_walk *walk);
__attribute__((warn_unused_result)) bool evreach_find_read_size(evreach_walk *walk);
__attribute__((warn_unused_result)) bool evreach_find_route(evreach_walk *walk);
__attribute__((warn_unused_result)) bool evreach_find_cross_without_link(evreach_walk *walk);
__attribute__((warn_unused_result)) bool evreach_find_no_subscriber(evreach_walk *walk);

#endif
