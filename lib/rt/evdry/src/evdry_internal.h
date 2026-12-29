#ifndef LIB_RT_EVDRY_SRC_EVDRY_INTERNAL_H
#define LIB_RT_EVDRY_SRC_EVDRY_INTERNAL_H

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#include "lib/rt/evdry/evdry.h"

enum { EVDRY_USE_EMIT = 1, EVDRY_USE_CONSUME = 2, EVDRY_MIN_PEER_STEP = 256 };

typedef struct evdry_standin_counts {
    uint16_t entry_count;
    uint16_t input_count;
    uint16_t outlet_count;
    uint16_t route_count;
    uint16_t lib_count;
    uint16_t lib_entries;
    bool has_peer;
} evdry_standin_counts;

typedef struct evdry_standin_mem {
    unsigned char *cursor;
    size_t remaining;
} evdry_standin_mem;

typedef struct evdry_standin_args {
    void *memory;
    size_t bytes;
    const evdry_standin_counts *counts;
} evdry_standin_args;

__attribute__((warn_unused_result)) bool evdry_aligned(const void *pointer);
__attribute__((warn_unused_result)) bool evdry_align8_add(size_t base, size_t extra, size_t *out);
__attribute__((warn_unused_result)) size_t evdry_align8_value(size_t bytes);
void evdry_report_clear(evdry_report *report);
__attribute__((warn_unused_result)) evdry_rc evdry_fail(evdry_report *report, evdry_rc result);
__attribute__((warn_unused_result)) bool evdry_place_holds(const ev_system *system, const ev_application *application, uint16_t system_index);
__attribute__((warn_unused_result)) bool evdry_place_need(const evdry_need_args *args, evdry_need_bytes *need);
void evdry_place_states(const evdry *dry, const evplan *plan);
__attribute__((warn_unused_result)) bool evdry_foreign_counts(const ev_system *system, uint16_t system_index, evdry_standin_counts *counts,
                                                              evdry_report *report);
__attribute__((warn_unused_result)) evdry_rc evdry_build_standin(evdry *dry, const evdry_standin_args *args, evdry_report *report);
void evdry_rebase_trial(evdry *dry, void *trial_base);
void evdry_reset_trial_plan(evdry *dry);
__attribute__((warn_unused_result)) bool evdry_record_fits(const ev_entry *entry, uint32_t *bytes);

#endif
