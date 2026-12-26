#ifndef SYSTEMS_DESK_GUEST_INPUT_INPUT_H
#define SYSTEMS_DESK_GUEST_INPUT_INPUT_H

#include <stdbool.h>
#include <stdint.h>

#include "lib/rt/evdecl/evdecl.h"
#include "systems/desk/guest/catalog/guest_catalog.h"
#include "systems/desk/shared/key_plan/key_plan.h"

enum {
    INPUT_SITES_MAX = 32,
    INPUT_QUEUE_MAX = KEY_PLAN_STEPS_MAX,
    INPUT_MOVE_DELAY_US = 20000,
    INPUT_BUTTON_DELAY_US = 40000,
    INPUT_KEY_DELAY_US = 20000
};

enum {
    INPUT_ACTIVE_IDLE = 0,
    INPUT_ACTIVE_CLICK = 1,
    INPUT_ACTIVE_TYPE = 2,
    INPUT_ACTIVE_KEY = 3,
    INPUT_ACTIVE_MOVE = 4,
    INPUT_ACTIVE_BLOB_TYPE = 5
};

enum {
    INPUT_PHASE_RUNNING = 0,
    INPUT_PHASE_PRESS = 1,
    INPUT_PHASE_RELEASE = 2,
    INPUT_PHASE_WAIT_DONE = 3
};

typedef struct input_site_count {
    uint16_t site_id;
    uint16_t reserved;
    uint32_t submits;
} input_site_count;

typedef key_plan_step input_key_step;

typedef struct input_click_plan {
    uint32_t target_x;
    uint32_t target_y;
    uint8_t button;
    uint8_t reserved[3];
} input_click_plan;

typedef struct input_state {
    uint32_t actions_cap;
    uint32_t runs_cap;
    uint32_t submits_cap;
    uint32_t frame_width;
    uint32_t frame_height;
    uint32_t last_x;
    uint32_t last_y;
    uint32_t actions_in_run;
    uint32_t runs_today;
    uint32_t site_count;
    uint64_t next_request_id;
    uint64_t last_request_id;
    int64_t current_day;
    uint64_t current_run_id;
    uint32_t queue_len;
    uint32_t queue_pos;
    uint32_t text_char_len;
    uint32_t text_bytes;
    uint32_t text_pos;
    uint32_t blob_offset;
    uint32_t blob_length;
    uint32_t blob_key_total;
    uint32_t blob_key_index;
    uint16_t current_site_id;
    uint8_t caps_set;
    uint8_t has_day;
    uint8_t run_blocked;
    uint8_t active_kind;
    uint8_t phase;
    uint8_t cut_at_start;
    uint8_t blob_hash[EV_BLOB_HASH_BYTES];
    input_click_plan click;
    input_key_step queue[INPUT_QUEUE_MAX];
    input_site_count sites[INPUT_SITES_MAX];
    uint8_t text[GUEST_TEXT_MAX];
} input_state;

extern const ev_module input_module;

#endif
