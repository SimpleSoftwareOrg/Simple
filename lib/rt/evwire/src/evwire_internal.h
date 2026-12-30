#ifndef LIB_RT_EVWIRE_SRC_EVWIRE_INTERNAL_H
#define LIB_RT_EVWIRE_SRC_EVWIRE_INTERNAL_H

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#include "lib/rt/evcat/evcat.h"
#include "lib/rt/evdecl/evdecl.h"
#include "lib/rt/evwire/evwire.h"

typedef enum { EVWIRE_ROW_HANDLER = 0, EVWIRE_ROW_EMIT, EVWIRE_ROW_FOLD } evwire_row_form;

typedef struct evwire_row {
    evwire_row_form form;
    uint16_t kind;
    uint16_t number;
    uint16_t handler;
    uint16_t selector;
    uint16_t index;
    uint32_t least;
    const ev_entry *entry;
    const ev_handler *handler_row;
    const ev_emit *emit_row;
    const ev_fold *fold_row;
} evwire_row;

typedef struct evwire_detail {
    uint16_t kind;
    uint16_t other;
    uint64_t bytes;
    uint64_t limit;
} evwire_detail;

typedef struct evwire_walk evwire_walk;

typedef struct evwire_visit {
    evwire_walk *walk;
} evwire_visit;

typedef enum {
    EVWIRE_CHECK_NONE = 0,
    EVWIRE_CHECK_ARG,
    EVWIRE_CHECK_CAPS,
    EVWIRE_CHECK_UNKNOWN,
    EVWIRE_CHECK_MISMATCH,
    EVWIRE_CHECK_RUNTIME,
    EVWIRE_CHECK_CROSSING,
    EVWIRE_CHECK_SLOT
} evwire_row_mode;

typedef evwire_finding (*evwire_rule)(evwire_walk *walk);
typedef evwire_finding (*evwire_visitor)(const evwire_visit *visit);
typedef evwire_finding (*evwire_ref_rule)(evwire_walk *walk, const ev_kind_ref *ref, uint16_t index);
typedef evwire_finding (*evwire_route_rule)(evwire_walk *walk, const ev_route *route, uint16_t index);
typedef bool (*evwire_kind_test)(const evwire_walk *walk, const evwire_row *row, uint16_t kind);

struct evwire_walk {
    const ev_application *application;
    evwire_mode mode;
    evwire_report report;
    evwire_row_mode row_mode;
    const ev_system *system_decl;
    const ev_subsystem *subsystem_decl;
    const ev_instance *instance_decl;
    const ev_module *module;
    uint16_t system;
    uint16_t subsystem;
    uint16_t instance;
    uint16_t number;
    uint16_t scope;
};

enum { EVWIRE_SLOT_BASE = EV_SCOPE_SLOT * EV_SCOPE_KINDS };

void evwire_report_clear(evwire_report *report);
void evwire_walk_start(evwire_walk *walk, const evwire_args *args);
__attribute__((warn_unused_result)) evwire_finding evwire_fail(evwire_walk *walk, evwire_finding finding, uint16_t kind, uint16_t other);
__attribute__((warn_unused_result)) evwire_finding evwire_fail_detail(evwire_walk *walk, evwire_finding finding, const evwire_detail *detail);
void evwire_enter_system(evwire_walk *walk, uint16_t system);
void evwire_enter_subsystem(evwire_walk *walk, uint16_t subsystem);
void evwire_leave_system(evwire_walk *walk);

__attribute__((warn_unused_result)) evwire_finding evwire_each_system(evwire_walk *walk, evwire_visitor visitor);
__attribute__((warn_unused_result)) evwire_finding evwire_each_subsystem(evwire_walk *walk, evwire_visitor visitor);
__attribute__((warn_unused_result)) evwire_finding evwire_each_instance(evwire_walk *walk, evwire_visitor visitor);
__attribute__((warn_unused_result)) evwire_finding evwire_each_row(evwire_walk *walk, evwire_row_mode mode);
__attribute__((warn_unused_result)) evwire_finding evwire_instance_rows(const evwire_visit *visit);
__attribute__((warn_unused_result)) evwire_finding evwire_row_arg(evwire_walk *walk, const evwire_row *row);
__attribute__((warn_unused_result)) evwire_finding evwire_row_caps(evwire_walk *walk, const evwire_row *row);
__attribute__((warn_unused_result)) evwire_finding evwire_unknown_row(evwire_walk *walk, const evwire_row *row);
__attribute__((warn_unused_result)) evwire_finding evwire_mismatch_row(evwire_walk *walk, const evwire_row *row);
__attribute__((warn_unused_result)) evwire_finding evwire_runtime_row(evwire_walk *walk, const evwire_row *row);
__attribute__((warn_unused_result)) evwire_finding evwire_crossing_row(evwire_walk *walk, const evwire_row *row);
__attribute__((warn_unused_result)) evwire_finding evwire_slot_row(evwire_walk *walk, const evwire_row *row);
__attribute__((warn_unused_result)) evwire_finding evwire_each_ref(evwire_walk *walk, evwire_ref_rule rule);
__attribute__((warn_unused_result)) evwire_finding evwire_each_route(evwire_walk *walk, evwire_route_rule rule);
__attribute__((warn_unused_result)) evwire_finding evwire_route_fail(evwire_walk *walk, evwire_finding finding, uint16_t system, uint16_t kind);

void evwire_handler_row(const ev_module *module, uint16_t handler, evwire_row *row);
void evwire_emit_row(const ev_module *module, uint16_t handler, uint16_t emit, evwire_row *row);
void evwire_fold_row(const ev_module *module, uint16_t selector, uint16_t fold, evwire_row *row);

__attribute__((warn_unused_result)) bool evwire_is_slot(uint16_t kind);
__attribute__((warn_unused_result)) uint16_t evwire_scope_of(uint16_t kind);
__attribute__((warn_unused_result)) uint16_t evwire_kind_at(uint16_t scope, uint32_t index);
__attribute__((warn_unused_result)) uint16_t evwire_row_kind_count(const evwire_walk *walk, const evwire_row *row);
__attribute__((warn_unused_result)) uint16_t evwire_row_kind(const evwire_walk *walk, const evwire_row *row, uint16_t nth);
__attribute__((warn_unused_result)) uint16_t evwire_row_first(const evwire_walk *walk, const evwire_row *row, evwire_kind_test test);
__attribute__((warn_unused_result)) uint16_t evwire_resolve(const ev_system *system, const ev_subsystem *subsystem, const ev_instance *instance,
                                                            uint16_t slot);
__attribute__((warn_unused_result)) uint16_t evwire_bind_of_slot(const ev_instance *instance, uint16_t slot, uint16_t nth);
__attribute__((warn_unused_result)) uint16_t evwire_listed_at(const ev_catalog *catalog, const ev_entry *entry);
__attribute__((warn_unused_result)) const ev_entry *evwire_system_entry(const ev_system *system, uint16_t kind);
__attribute__((warn_unused_result)) uint16_t evwire_route_into(const ev_route *route);
__attribute__((warn_unused_result)) uint16_t evwire_route_into_kind(const ev_route *route);
__attribute__((warn_unused_result)) const ev_instance *evwire_numbered(const ev_system *system, uint16_t number);
__attribute__((warn_unused_result)) bool evwire_emits_only_wake(const evwire_walk *walk, uint16_t handler);

__attribute__((warn_unused_result)) size_t evwire_name_bytes(const char *name);
__attribute__((warn_unused_result)) uint32_t evwire_name_words(const char *name);
__attribute__((warn_unused_result)) bool evwire_same_name(const char *left, const char *right);
__attribute__((warn_unused_result)) bool evwire_prefix_is(const char *name, const char *word);
__attribute__((warn_unused_result)) bool evwire_same_prefix(const char *left, const char *right);
__attribute__((warn_unused_result)) bool evwire_second_word_is(const char *name, const char *word);

__attribute__((warn_unused_result)) evwire_finding evwire_find_arg(evwire_walk *walk);
__attribute__((warn_unused_result)) evwire_finding evwire_find_too_many(evwire_walk *walk);
__attribute__((warn_unused_result)) evwire_finding evwire_find_name(evwire_walk *walk);
__attribute__((warn_unused_result)) evwire_finding evwire_find_name_twice(evwire_walk *walk);
__attribute__((warn_unused_result)) evwire_finding evwire_find_catalog(evwire_walk *walk);
__attribute__((warn_unused_result)) evwire_finding evwire_find_scope(evwire_walk *walk);
__attribute__((warn_unused_result)) evwire_finding evwire_find_entry_clash(evwire_walk *walk);
__attribute__((warn_unused_result)) evwire_finding evwire_find_foreign(evwire_walk *walk);
__attribute__((warn_unused_result)) evwire_finding evwire_find_instance(evwire_walk *walk);
__attribute__((warn_unused_result)) evwire_finding evwire_find_slot(evwire_walk *walk);
__attribute__((warn_unused_result)) evwire_finding evwire_find_unknown_kind(evwire_walk *walk);
__attribute__((warn_unused_result)) evwire_finding evwire_find_entry_mismatch(evwire_walk *walk);
__attribute__((warn_unused_result)) evwire_finding evwire_find_runtime_kind(evwire_walk *walk);
__attribute__((warn_unused_result)) evwire_finding evwire_find_handler_twice(evwire_walk *walk);
__attribute__((warn_unused_result)) evwire_finding evwire_find_internal_crosses(evwire_walk *walk);
__attribute__((warn_unused_result)) evwire_finding evwire_find_module_clash(evwire_walk *walk);

#endif
