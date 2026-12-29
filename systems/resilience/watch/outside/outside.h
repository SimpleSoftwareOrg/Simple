#ifndef SYSTEMS_RESILIENCE_WATCH_OUTSIDE_OUTSIDE_H
#define SYSTEMS_RESILIENCE_WATCH_OUTSIDE_OUTSIDE_H

#include <stdbool.h>
#include <stdint.h>

#include "lib/mod/clock/catalog/clockwake.h"
#include "lib/mod/resilience/catalog/resilience_catalog.h"
#include "lib/rt/evdecl/evdecl.h"
#include "systems/resilience/watch/catalog/watch_catalog.h"

enum {
    OUTSIDE_MAX_SETS = 32,
    OUTSIDE_MAX_ROWS = 64,
    OUTSIDE_PEAKS = 9,
    OUTSIDE_WARN_SLOTS = 6,
    OUTSIDE_DAY_S = 86400,
    OUTSIDE_COPY_LIMIT_S = 7200,
    OUTSIDE_RESTORE_LIMIT_S = 691200,
    OUTSIDE_SMALLER_WINDOW_S = 691200,
    OUTSIDE_OLDEST_QUIET_S = 691200,
    OUTSIDE_PER_OUTSIDE_SEEN = 6,
    OUTSIDE_PER_TICK = 64,
    OUTSIDE_MICROS_PER_S = 1000000
};

typedef struct outside_rule {
    char set[RESILIENCE_SET_BYTES];
    uint32_t copy_limit_s;
    uint32_t restore_limit_s;
    uint32_t oldest_limit_s;
} outside_rule;

typedef struct outside_peak {
    uint64_t bytes;
    int64_t taken_us;
} outside_peak;

typedef struct outside_row {
    char set[RESILIENCE_SET_BYTES];
    int64_t taken_us;
    uint64_t bytes;
    int64_t oldest_us;
    int64_t restored_us;
    int64_t equal_us;
    int64_t failed_since_us;
    int64_t differs_since_us;
    int64_t smaller_since_us;
    int64_t oldest_moved_us;
    int64_t history_since_us;
    int64_t told_taken_us;
    int64_t told_restored_us;
    int64_t warned_since[OUTSIDE_WARN_SLOTS];
    outside_peak peaks[OUTSIDE_PEAKS];
    uint32_t copy_limit_s;
    uint32_t restore_limit_s;
    uint32_t oldest_limit_s;
    uint8_t used;
    uint8_t configured;
    uint8_t seen;
    uint8_t outcome;
    uint8_t equal;
    uint8_t warned_mask;
    uint8_t history_bad;
    uint8_t reserved;
} outside_row;

typedef struct outside_book {
    outside_row rows[OUTSIDE_MAX_ROWS];
    int64_t first_start_us;
    uint32_t wake_s;
    uint8_t started;
    uint8_t reserved[3];
} outside_book;

typedef struct outside_state {
    outside_book book;
} outside_state;

typedef struct outside_scratch {
    outside_book after;
} outside_scratch;

extern const ev_module outside_module;
extern const clockwake_probe outside_clock_probe;

__attribute__((warn_unused_result)) bool outside_state_init(outside_state *state, const outside_rule *rules, uint32_t count);
__attribute__((warn_unused_result)) const outside_row *outside_find(const outside_book *book, const char set[RESILIENCE_SET_BYTES]);
__attribute__((warn_unused_result)) bool outside_is_open(const outside_row *row);
__attribute__((warn_unused_result)) bool outside_is_good(const outside_book *book, const outside_row *row, int64_t now_us);
__attribute__((warn_unused_result)) clockwake_need outside_need(const outside_book *book, int64_t time_us);

#endif
