#ifndef SYSTEMS_DESK_WORK_SITE_REST_SITE_REST_H
#define SYSTEMS_DESK_WORK_SITE_REST_SITE_REST_H

#include <stdbool.h>
#include <stdint.h>

#include "lib/rt/evdecl/evdecl.h"
#include "systems/desk/work/catalog/work_catalog.h"

enum {
    SITE_REST_MAX_SITES = 32,
    SITE_REST_MAX_ITEMS = 256,
    SITE_REST_MAX_RUNS = 64,
    SITE_REST_WARNING_SLOTS = 16,
    SITE_REST_WARN_CAP_S = 2592000,
    SITE_REST_WARN_WINDOW_S = 604800
};

enum {
    SITE_REST_IDLE = 0,
    SITE_REST_ACTIVE = 1,
    SITE_REST_WAITING_PERSON = 2,
    SITE_REST_RESTING = 3
};

typedef struct site_rest_site {
    uint8_t site_key[WORK_HASH_BYTES];
    int64_t rest_until_us;
    int64_t last_run_end_us;
    int64_t last_warning_time_us;
    int64_t warning_times_us[SITE_REST_WARNING_SLOTS];
    uint64_t order_rank;
    uint32_t rest_run_id;
    uint32_t rest_length_s;
    uint32_t last_warning_rest_s;
    uint8_t rest_stop_reason;
    uint8_t has_rest;
    uint8_t has_last_run_end;
    uint8_t used;
    uint8_t enabled;
    uint8_t has_warning;
    uint8_t warning_cursor;
    uint8_t warning_count;
    uint8_t looking;
    uint8_t reserved[3];
    uint8_t looking_hash[WORK_HASH_BYTES];
} site_rest_site;

typedef struct site_rest_item {
    uint8_t site_key[WORK_HASH_BYTES];
    int64_t opened_time_us;
    int64_t rest_until_us;
    uint64_t order_rank;
    uint32_t run_id;
    uint8_t stop_reason;
    uint8_t used;
    uint8_t reserved[2];
} site_rest_item;

typedef struct site_rest_run_ref {
    uint8_t site_key[WORK_HASH_BYTES];
    uint32_t run_id;
    uint8_t used;
    uint8_t reserved[3];
} site_rest_run_ref;

typedef struct site_rest_state {
    int64_t last_tick_time_us;
    uint64_t next_site_order;
    uint64_t next_item_order;
    uint32_t warning_rest_s;
    uint32_t other_rest_s;
    uint32_t run_gap_s;
    uint32_t active_run_id;
    uint32_t run_ring_cursor;
    uint16_t work_start_min;
    uint16_t work_end_min;
    uint8_t has_run_gap;
    uint8_t hours_enabled;
    uint8_t has_active_run;
    uint8_t has_tick_time;
    uint8_t reserved[4];
    uint8_t active_site_key[WORK_HASH_BYTES];
    site_rest_site sites[SITE_REST_MAX_SITES];
    site_rest_item items[SITE_REST_MAX_ITEMS];
    site_rest_run_ref runs[SITE_REST_MAX_RUNS];
} site_rest_state;

typedef struct site_rest_decision {
    int64_t until_us;
    uint32_t run_id;
    uint8_t allowed;
    uint8_t reason;
    uint8_t stop_reason;
    uint8_t reserved[5];
} site_rest_decision;

typedef struct site_rest_site_info {
    uint8_t site_key[WORK_HASH_BYTES];
    int64_t rest_until_us;
    int64_t last_run_end_us;
    int64_t gap_until_us;
    uint32_t active_run_id;
    uint32_t wait_run_id;
    uint32_t open_item_count;
    uint32_t rest_length_s;
    uint32_t warnings_7d;
    uint8_t state_code;
    uint8_t wait_stop_reason;
    uint8_t resting;
    uint8_t active;
    uint8_t has_last_run_end;
    uint8_t enabled;
    uint8_t reserved[6];
} site_rest_site_info;

typedef struct site_rest_item_info {
    uint8_t site_key[WORK_HASH_BYTES];
    int64_t opened_time_us;
    int64_t rest_until_us;
    uint64_t order_rank;
    uint32_t run_id;
    uint8_t stop_reason;
    uint8_t reserved[3];
} site_rest_item_info;

void site_rest_site_key(uint16_t site_id, uint8_t out[WORK_HASH_BYTES]);
__attribute__((warn_unused_result)) site_rest_decision site_rest_may_start(const site_rest_state *state,
                                                                           const uint8_t site_key[WORK_HASH_BYTES],
                                                                           int64_t now_us);
__attribute__((warn_unused_result)) bool site_rest_get_site(const site_rest_state *state, const uint8_t site_key[WORK_HASH_BYTES],
                                                            int64_t now_us, site_rest_site_info *info);
__attribute__((warn_unused_result)) uint32_t site_rest_list_open(const site_rest_state *state, site_rest_item_info *items, uint32_t items_cap);
__attribute__((warn_unused_result)) uint32_t site_rest_open_count(const site_rest_state *state);
__attribute__((warn_unused_result)) uint32_t site_rest_site_count(const site_rest_state *state);
__attribute__((warn_unused_result)) uint32_t site_rest_warning_rest_s(const site_rest_state *state);
__attribute__((warn_unused_result)) uint32_t site_rest_other_rest_s(const site_rest_state *state);
__attribute__((warn_unused_result)) uint32_t site_rest_run_gap_s(const site_rest_state *state);
__attribute__((warn_unused_result)) bool site_rest_hours_enabled(const site_rest_state *state);
__attribute__((warn_unused_result)) uint16_t site_rest_work_start_min(const site_rest_state *state);
__attribute__((warn_unused_result)) uint16_t site_rest_work_end_min(const site_rest_state *state);
__attribute__((warn_unused_result)) bool site_rest_is_warning_stop(uint8_t stop_reason);
__attribute__((warn_unused_result)) bool site_rest_site_enabled(const site_rest_state *state, const uint8_t site_key[WORK_HASH_BYTES]);
__attribute__((warn_unused_result)) bool site_rest_site_looking(const site_rest_state *state, const uint8_t site_key[WORK_HASH_BYTES],
                                                                const uint8_t site_hash[WORK_HASH_BYTES]);

extern const ev_module site_rest_module;

#endif
