#ifndef LIB_MOD_EXPLORE_EXPLOREPLAN_EXPLOREPLAN_H
#define LIB_MOD_EXPLORE_EXPLOREPLAN_EXPLOREPLAN_H

#include <stdbool.h>
#include <stdint.h>

#include "lib/ds/explorepick/explorepick.h"
#include "lib/mod/clock/catalog/clockwake.h"
#include "lib/mod/explore/catalog/explore_catalog.h"
#include "lib/rt/evdecl/evdecl.h"

enum {
    EXPLOREPLAN_MAX_TARGETS = 1024,
    EXPLOREPLAN_MAX_ROWS = 1024,
    EXPLOREPLAN_MAX_STOPS = 1024,
    EXPLOREPLAN_HISTORY = 64,
    EXPLOREPLAN_PER_STEP = 64,
    EXPLOREPLAN_DAY_S = 86400,
    EXPLOREPLAN_TARGET_GAP_S = 600,
    EXPLOREPLAN_SEED_HOUR_S = 3600,
    EXPLOREPLAN_SEED_STEP = 20000,
    EXPLOREPLAN_SEED_NODES = 64,
    EXPLOREPLAN_SEED_HOURS = EXPLOREPICK_SEEDS / (EXPLOREPLAN_SEED_STEP * EXPLOREPLAN_SEED_NODES),
    EXPLOREPLAN_DEFAULT_WEIGHT = 1,
    EXPLOREPLAN_MICROS_PER_S = 1000000
};

enum {
    EXPLOREPLAN_BIND_VERSION_TOLD = 0,
    EXPLOREPLAN_BIND_TARGET = 1,
    EXPLOREPLAN_BIND_TALLY = 2,
    EXPLOREPLAN_BIND_RESTED = 3,
    EXPLOREPLAN_BIND_CASE_OPENED = 4,
    EXPLOREPLAN_BIND_CASE_CLOSED = 5,
    EXPLOREPLAN_BIND_SWITCHED = 6,
    EXPLOREPLAN_BIND_REFUSED = 7,
    EXPLOREPLAN_BIND_CLOCK_TICK = 8,
    EXPLOREPLAN_BIND_CLOCK_WAKE = 9,
    EXPLOREPLAN_BIND_COUNT = 10
};

typedef struct exploreplan_hist_entry {
    uint8_t app_digest[EXPLORE_DIGEST_BYTES];
    uint64_t app_first;
    uint64_t last_version;
    uint64_t last_screens_first;
} exploreplan_hist_entry;

typedef struct exploreplan_target {
    uint64_t name_no;
    int64_t last_emit_us;
    uint32_t target;
    uint32_t project;
    uint32_t open_cases;
    uint16_t name_bytes;
    uint16_t row_count;
    uint8_t kind;
    uint8_t has_screen;
    uint8_t person_held;
    uint8_t has_emitted;
    uint8_t hist_count;
    uint8_t hist_lost;
    uint8_t used;
    uint8_t reserved;
    char name[EXPLORE_NAME_MOST];
    exploreplan_hist_entry hist[EXPLOREPLAN_HISTORY];
} exploreplan_target;

typedef struct exploreplan_pending_stop {
    explore_target record;
    int64_t last_emit_us;
    char name[EXPLORE_NAME_MOST];
    uint8_t has_emitted;
    uint8_t used;
    uint8_t reserved[6];
} exploreplan_pending_stop;

typedef struct exploreplan_row {
    explorepick_row pick;
    uint64_t good_version;
    uint64_t told;
    uint64_t app_first;
    uint64_t screens_first;
    int64_t changed_us;
    int64_t rested_until_us;
    uint8_t app_digest[EXPLORE_DIGEST_BYTES];
    uint8_t screens_digest[EXPLORE_DIGEST_BYTES];
    uint32_t target_idx;
    uint32_t target;
    uint8_t live;
    uint8_t in_step;
    uint8_t has_changed;
    uint8_t changed_known;
    uint8_t has_screen;
    uint8_t why;
    uint8_t dirty;
    uint8_t announced;
    uint8_t used;
    uint8_t reserved[7];
} exploreplan_row;

typedef struct exploreplan_book {
    exploreplan_target targets[EXPLOREPLAN_MAX_TARGETS];
    exploreplan_row rows[EXPLOREPLAN_MAX_ROWS];
    exploreplan_pending_stop stops[EXPLOREPLAN_MAX_STOPS];
    uint64_t next_version;
    uint64_t screens_first;
    uint64_t starts;
    uint32_t next_target;
    uint32_t wake_s;
    uint32_t refused_count;
    uint8_t screens_digest[EXPLORE_DIGEST_BYTES];
    uint8_t has_screens;
    uint8_t search_on;
    uint8_t last_refused_reason;
    uint8_t reserved;
} exploreplan_book;

typedef struct exploreplan_state {
    exploreplan_book book;
} exploreplan_state;

typedef struct exploreplan_scratch {
    exploreplan_book after;
} exploreplan_scratch;

typedef struct exploreplan_target_ref {
    uint32_t project;
    uint8_t kind;
    uint16_t name_bytes;
    const unsigned char *name;
} exploreplan_target_ref;

typedef struct exploreplan_seed_range {
    uint64_t version;
    uint64_t first_piece;
    uint64_t count;
    int64_t until_us;
    uint32_t target;
    uint16_t node;
    uint16_t reserved;
} exploreplan_seed_range;

typedef struct exploreplan_seed_ask {
    uint64_t version;
    int64_t now_us;
    uint16_t node;
    uint16_t reserved[3];
} exploreplan_seed_ask;

typedef struct exploreplan_pick_out {
    explorepick_row *rows;
    uint32_t cap;
    int64_t now_us;
    bool time_known;
} exploreplan_pick_out;

extern const ev_module exploreplan_module;
extern const clockwake_probe exploreplan_clock_probe;

void exploreplan_state_init(exploreplan_state *state);
__attribute__((warn_unused_result)) bool exploreplan_name_key(const exploreplan_target_ref *ref, uint64_t *number);
__attribute__((warn_unused_result)) const exploreplan_target *exploreplan_find_target_by_id(const exploreplan_book *book, uint32_t target);
__attribute__((warn_unused_result)) const exploreplan_target *exploreplan_find_target_by_ref(const exploreplan_book *book, const exploreplan_target_ref *ref);
__attribute__((warn_unused_result)) const exploreplan_row *exploreplan_find_row_by_version(const exploreplan_book *book, uint64_t version);
__attribute__((warn_unused_result)) const exploreplan_row *exploreplan_find_row(const exploreplan_book *book, uint32_t target, uint64_t version);
__attribute__((warn_unused_result)) uint32_t exploreplan_row_count(const exploreplan_book *book);
__attribute__((warn_unused_result)) uint32_t exploreplan_target_count(const exploreplan_book *book);
__attribute__((warn_unused_result)) uint32_t exploreplan_stop_count(const exploreplan_book *book);
__attribute__((warn_unused_result)) uint8_t exploreplan_rank_of(const exploreplan_row *row, int64_t now_us, bool time_known);
__attribute__((warn_unused_result)) bool exploreplan_row_is_rested(const exploreplan_row *row, int64_t now_us, bool time_known);
__attribute__((warn_unused_result)) bool exploreplan_target_is_held(const exploreplan_book *book, uint32_t target);
__attribute__((warn_unused_result)) bool exploreplan_take_seeds(const exploreplan_book *book, const exploreplan_seed_ask *ask,
                                                                exploreplan_seed_range *result);
__attribute__((warn_unused_result)) uint32_t exploreplan_fill_pick(const exploreplan_book *book, const exploreplan_pick_out *pick);
__attribute__((warn_unused_result)) clockwake_need exploreplan_need(const exploreplan_book *book, int64_t now_us, bool time_known);

#endif
