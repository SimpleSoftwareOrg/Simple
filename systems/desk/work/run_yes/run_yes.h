#ifndef SYSTEMS_DESK_WORK_RUN_YES_RUN_YES_H
#define SYSTEMS_DESK_WORK_RUN_YES_RUN_YES_H

#include <stdbool.h>
#include <stdint.h>

#include "lib/rt/evdecl/evdecl.h"
#include "systems/desk/work/catalog/work_catalog.h"

typedef struct run_yes_state {
    int64_t given_time_us;
    int64_t end_time_us;
    uint64_t last_num;
    uint32_t person_id;
    uint32_t used_run_id;
    uint32_t run_id;
    uint8_t given;
    uint8_t taken_back;
    uint8_t used;
    uint8_t has_plan;
    uint8_t own_test;
    uint8_t run_open;
    uint8_t reserved[2];
    uint8_t plan_hash[WORK_HASH_BYTES];
    uint8_t site_hash[WORK_HASH_BYTES];
    uint8_t yes_plan_hash[WORK_HASH_BYTES];
    uint8_t yes_site_hash[WORK_HASH_BYTES];
    uint8_t yes_text_hash[WORK_HASH_BYTES];
    uint8_t yes_site_key[WORK_HASH_BYTES];
} run_yes_state;

typedef struct run_yes_start {
    const uint8_t *plan_hash;
    const uint8_t *site_hash;
    const uint8_t *text_hash;
    int64_t time_us;
    uint16_t site_id;
} run_yes_start;

extern const ev_module run_yes_module;

uint8_t run_yes_start_problem(const run_yes_state *state, const run_yes_start *start);

#endif
