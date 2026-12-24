#ifndef SYSTEMS_DESK_WORK_PAGE_RUN_TESTS_PAGE_RUN_BENCH_H
#define SYSTEMS_DESK_WORK_PAGE_RUN_TESTS_PAGE_RUN_BENCH_H

#include "lib/mod/clock/catalog/clock_catalog.h"
#include "lib/mod/pageread/catalog/pageread_catalog.h"
#include "lib/rt/evtest/evtest.h"
#include "systems/desk/guest/catalog/guest_catalog.h"
#include "systems/desk/work/page_run/page_run.h"
#include "systems/desk/work/run/run.h"
#include "systems/desk/work/run_yes/run_yes.h"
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

bool page_bench_open(void);
bool page_bench_open_unreleased(void);
evtest_rc page_bench_looking(uint8_t site_seed, uint8_t released, uint8_t sender);
bool page_bench_may_look(void);
const page_run_state *page_bench_state(void);
page_bench_plan page_bench_usual(void);
evtest_rc page_bench_event(uint16_t kind, const void *payload, uint32_t len);
evtest_rc page_bench_load(const page_bench_plan *plan);
evtest_rc page_bench_want(uint8_t plan_seed);
evtest_rc page_bench_answer(uint8_t outcome);
evtest_rc page_bench_answer_num(uint64_t request_num, uint8_t outcome);
evtest_rc page_bench_released(void);
evtest_rc page_bench_released_num(uint64_t request_num);
evtest_rc page_bench_written(uint8_t answer);
evtest_rc page_bench_written_num(uint64_t request_num, uint8_t answer);
evtest_rc page_bench_taken(void);
evtest_rc page_bench_not_taken(uint16_t reason);
page_run_spot page_bench_link(void);
evtest_rc page_bench_found(uint8_t outcome, const page_run_spot *spot);
evtest_rc page_bench_ticks(uint32_t count);
evtest_rc page_bench_restart(void);
evtest_rc page_bench_clear(uint16_t site_id);
bool page_bench_start(void);
bool page_bench_through(void);
bool page_bench_begin(void);
bool page_bench_releases(uint8_t tries);
bool page_bench_settled(void);
bool page_bench_reach(uint8_t page_state);
bool page_bench_said(uint16_t kind, void *event, uint32_t bytes);
uint32_t page_bench_count(void);
bool page_bench_rejected(uint16_t reason);
bool page_bench_ended(uint8_t result, uint8_t stop_reason, uint8_t next_action);
bool page_bench_stopped(uint8_t why, uint8_t outcome);
evtest_rc page_bench_next(void);
int64_t page_bench_now(void);
void page_bench_clock(int64_t seconds);
evtest_kit *page_bench_kit(void);

#endif
