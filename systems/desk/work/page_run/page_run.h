#ifndef SYSTEMS_DESK_WORK_PAGE_RUN_PAGE_RUN_H
#define SYSTEMS_DESK_WORK_PAGE_RUN_PAGE_RUN_H

#include <stdbool.h>
#include <stdint.h>

#include "lib/rt/evdecl/evdecl.h"
#include "systems/desk/work/catalog/work_catalog.h"

enum {
    PAGE_RUN_ANSWER_LIMIT_S = 15,
    PAGE_RUN_YES_LIMIT_S = 25,
    PAGE_RUN_YES_GOOD_S = 20,
    PAGE_RUN_LOOK_PAUSE_TICKS = 2,
    PAGE_RUN_ACT_LIMIT_S = 5,
    PAGE_RUN_RELEASE_TRIES = 3
};

typedef struct page_run_spot {
    int32_t left;
    int32_t top;
    int32_t width;
    int32_t height;
    uint16_t point_x;
    uint16_t point_y;
} page_run_spot;

typedef struct page_run_state {
    uint64_t first_num;
    uint64_t last_num;
    uint64_t open_num;
    int64_t yes_asked_us;
    int64_t yes_end_us;
    uint32_t run_id;
    uint32_t waited_s;
    uint32_t asked_s;
    uint32_t paused_ticks;
    uint32_t wake_s;
    uint32_t yes_age_s;
    page_run_spot spot;
    uint16_t site_id;
    uint16_t step_index;
    uint16_t step_count;
    uint8_t has_plan;
    uint8_t job;
    uint8_t screen_count;
    uint8_t active;
    uint8_t page_state;
    uint8_t part;
    uint8_t tick_fresh;
    uint8_t last_outcome;
    uint8_t own_test;
    uint8_t ending;
    uint8_t release_tries;
    uint8_t yes_held;
    uint8_t acted;
    uint8_t reserved[5];
    uint8_t plan_hash[WORK_HASH_BYTES];
    uint8_t site_hash[WORK_HASH_BYTES];
    uint8_t active_plan_hash[WORK_HASH_BYTES];
    uint8_t active_site_hash[WORK_HASH_BYTES];
    uint8_t content_hash[WORK_HASH_BYTES];
    uint8_t job_id[WORK_JOB_ID_BYTES];
    uint8_t pub_id[WORK_PUB_ID_BYTES];
    uint8_t screen_controls[WORK_PAGE_SCREENS_MAX];
    work_page_step steps[WORK_PAGE_STEPS_MAX];
} page_run_state;

extern const ev_module page_run_module;

#endif
