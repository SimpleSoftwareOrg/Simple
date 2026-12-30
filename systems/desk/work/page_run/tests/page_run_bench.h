#ifndef SYSTEMS_DESK_WORK_PAGE_RUN_TESTS_PAGE_RUN_BENCH_H
#define SYSTEMS_DESK_WORK_PAGE_RUN_TESTS_PAGE_RUN_BENCH_H

#include "lib/mod/clock/catalog/clock_catalog.h"
#include "lib/mod/pageread/catalog/pageread_catalog.h"
#include "lib/rt/evtest/evtest.h"
#include "systems/desk/guest/catalog/guest_catalog.h"
#include "systems/desk/work/page_run/page_run.h"
#include "systems/desk/work/run/run.h"
#include "systems/desk/work/site_rest/site_rest.h"

enum {
    PAGE_BENCH_UNLOCKED = EV_SCOPE_FOREIGN * EV_SCOPE_KINDS + 0,
    PAGE_BENCH_MONITOR_UP = EV_SCOPE_FOREIGN * EV_SCOPE_KINDS + 1,
    PAGE_BENCH_TICK = EV_SCOPE_FOREIGN * EV_SCOPE_KINDS + 2,
    PAGE_BENCH_WAKE = EV_SCOPE_FOREIGN * EV_SCOPE_KINDS + 3,
    PAGE_BENCH_PLAN = 60,
    PAGE_BENCH_SITE = 90,
    PAGE_BENCH_SITE_ID = 7,
    PAGE_BENCH_WAIT_MS = 15000,
    PAGE_BENCH_OPENING_STATES = 10
};

typedef struct page_bench_plan {
    uint8_t plan_seed;
    uint8_t site_seed;
    uint8_t job;
    uint8_t kind;
    uint8_t controls;
    uint8_t steps;
    uint8_t own_test;
} page_bench_plan;

__attribute__((warn_unused_result)) bool page_bench_open(void);
__attribute__((warn_unused_result)) bool page_bench_open_unreleased(void);
__attribute__((warn_unused_result)) evtest_rc page_bench_looking(uint8_t site_seed, uint8_t released, uint8_t sender);
__attribute__((warn_unused_result)) bool page_bench_may_look(void);
__attribute__((warn_unused_result)) const page_run_state *page_bench_state(void);
__attribute__((warn_unused_result)) page_bench_plan page_bench_usual(void);
__attribute__((warn_unused_result)) evtest_rc page_bench_event(uint16_t kind, const void *payload, uint32_t len);
__attribute__((warn_unused_result)) evtest_rc page_bench_load(const page_bench_plan *plan);
__attribute__((warn_unused_result)) evtest_rc page_bench_want(uint8_t plan_seed);
__attribute__((warn_unused_result)) evtest_rc page_bench_answer(uint8_t outcome);
__attribute__((warn_unused_result)) evtest_rc page_bench_answer_num(uint64_t request_num, uint8_t outcome);
__attribute__((warn_unused_result)) evtest_rc page_bench_released(void);
__attribute__((warn_unused_result)) evtest_rc page_bench_released_num(uint64_t request_num);
__attribute__((warn_unused_result)) evtest_rc page_bench_written(uint8_t answer);
__attribute__((warn_unused_result)) evtest_rc page_bench_written_num(uint64_t request_num, uint8_t answer);
__attribute__((warn_unused_result)) evtest_rc page_bench_taken(void);
__attribute__((warn_unused_result)) evtest_rc page_bench_not_taken(uint16_t reason);
__attribute__((warn_unused_result)) page_run_spot page_bench_link(void);
__attribute__((warn_unused_result)) evtest_rc page_bench_found(uint8_t outcome, const page_run_spot *spot);
__attribute__((warn_unused_result)) evtest_rc page_bench_ticks(uint32_t count);
__attribute__((warn_unused_result)) evtest_rc page_bench_restart(void);
__attribute__((warn_unused_result)) evtest_rc page_bench_clear(uint16_t site_id);
__attribute__((warn_unused_result)) bool page_bench_start(void);
__attribute__((warn_unused_result)) bool page_bench_through(void);
__attribute__((warn_unused_result)) bool page_bench_begin(void);
__attribute__((warn_unused_result)) bool page_bench_releases(uint8_t tries);
__attribute__((warn_unused_result)) bool page_bench_settled(void);
__attribute__((warn_unused_result)) bool page_bench_reach(uint8_t page_state);
__attribute__((warn_unused_result)) bool page_bench_said(uint16_t kind, void *event, uint32_t bytes);
__attribute__((warn_unused_result)) uint32_t page_bench_count(void);
__attribute__((warn_unused_result)) bool page_bench_rejected(uint16_t reason);
__attribute__((warn_unused_result)) bool page_bench_ended(uint8_t result, uint8_t stop_reason, uint8_t next_action);
__attribute__((warn_unused_result)) bool page_bench_stopped(uint8_t why, uint8_t outcome);
__attribute__((warn_unused_result)) evtest_kit *page_bench_kit(void);

#endif
