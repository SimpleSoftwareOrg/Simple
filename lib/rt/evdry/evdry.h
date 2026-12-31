#ifndef LIB_RT_EVDRY_EVDRY_H
#define LIB_RT_EVDRY_EVDRY_H

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#include "lib/rt/evcontract/evcontract.h"
#include "lib/rt/evdecl/evdecl.h"
#include "lib/rt/evgraft/evgraft.h"
#include "lib/rt/evplan/evplan.h"
#include "lib/rt/evstep/evstep.h"
#include "lib/rt/evwire/evwire.h"
#include "lib/rt/rawfile/rawfile.h"

typedef enum {
    EVDRY_OK = 0,
    EVDRY_REFUSED,
    EVDRY_ARG,
    EVDRY_SYSTEM,
    EVDRY_RECORD_TYPE,
    EVDRY_SEQUENCE,
    EVDRY_UNKNOWN_KIND,
    EVDRY_NOT_INPUT,
    EVDRY_INVALID,
    EVDRY_NO_ROOM,
    EVDRY_LIMIT,
    EVDRY_MEMORY,
    EVDRY_GRAFT,
    EVDRY_PLAN,
    EVDRY_TWIN,
    EVDRY_SPOILED
} evdry_rc;

typedef void *(*evdry_begin_fn)(void *context);
typedef bool (*evdry_forget_fn)(void *context);

typedef struct evdry_twin_ops {
    evdry_begin_fn begin;
    evdry_forget_fn forget;
} evdry_twin_ops;

typedef struct evdry_twin {
    void *true_base;
    size_t view_bytes;
    const evdry_twin_ops *ops;
    void *context;
} evdry_twin;

typedef struct evdry_need_args {
    const ev_system *system;
    const ev_system *const *apps;
    const ev_application *application;
    uint16_t app_count;
    uint16_t system_index;
} evdry_need_args;

typedef struct evdry_need_bytes {
    size_t table_bytes;
    size_t state_bytes;
    size_t graft_table_bytes;
    uint32_t kinds;
    uint32_t refs;
    uint32_t instances;
    uint16_t standin_inputs;
    uint16_t standin_outlets;
    uint16_t standin_routes;
    bool has_peer;
} evdry_need_bytes;

typedef struct evdry_config {
    const ev_system *system;
    const ev_system *const *apps;
    const ev_application *application;
    uint16_t app_count;
    uint16_t system_index;
    evdry_twin twin;
    void *table_mem;
    size_t table_bytes;
    evplan_tables true_tables;
    evplan_tables trial_tables;
    void *scratch;
    uint32_t scratch_bytes;
    evstep_blob_fn blobs;
    void *blob_context;
    evstep_page *pages;
    uint32_t page_count;
    bool check_states;
} evdry_config;

typedef struct evdry_report {
    evdry_rc result;
    evplan_rc plan;
    evgraft_report graft;
    evwire_report wiring;
    uint64_t expected_seq;
    uint64_t found_seq;
    uint16_t kind;
} evdry_report;

typedef struct evdry {
    ev_system grafted;
    ev_system peer;
    ev_subsystem peer_sub;
    ev_catalog peer_catalog;
    const ev_system *app_systems[2];
    ev_application application;
    evplan true_plan;
    evplan trial_plan;
    evdry_twin twin;
    void *trial_base;
    void *scratch;
    uint32_t scratch_bytes;
    evstep_blob_fn blobs;
    void *blob_context;
    evstep_page *pages;
    uint32_t page_count;
    uint64_t next_seq;
    uint16_t system_index;
    bool check_states;
    bool open;
    bool spoiled;
} evdry;

__attribute__((warn_unused_result)) evdry_rc evdry_need(const evdry_need_args *args, evdry_need_bytes *need, evdry_report *report);
__attribute__((warn_unused_result)) evdry_rc evdry_open(evdry *dry, const evdry_config *config, evdry_report *report);
__attribute__((warn_unused_result)) evdry_rc evdry_take(evdry *dry, const rawfile_record *record);
__attribute__((warn_unused_result)) evdry_rc evdry_skip(evdry *dry, const rawfile_record *record);
__attribute__((warn_unused_result)) evdry_rc evdry_add(evdry *dry, const rawfile_record *record);
__attribute__((warn_unused_result)) evdry_rc evdry_try(evdry *dry, const evstep_input *input, evstep_area *area, evstep_result *result);
__attribute__((warn_unused_result)) evdry_rc evdry_clear(evdry *dry);
void evdry_close(evdry *dry);
__attribute__((warn_unused_result)) uint64_t evdry_next_seq(const evdry *dry);
__attribute__((warn_unused_result)) uint16_t evdry_system(const evdry *dry);
__attribute__((warn_unused_result)) const evplan *evdry_plan(const evdry *dry);
__attribute__((warn_unused_result)) const void *evdry_state(const evdry *dry, uint16_t selector, uint32_t *bytes);
__attribute__((warn_unused_result)) const char *evdry_result_name(evdry_rc result);

#endif
