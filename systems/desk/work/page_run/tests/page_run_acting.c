#include <string.h>

#include "systems/desk/work/page_run/tests/page_run_acting.h"

enum { ACTING_STEPS = 3, ACTING_WALK = 40, ACTING_USEC = 1000000 };

bool acting_load(uint8_t own_test) {
    _Alignas(8) unsigned char bytes[WORK_PAGE_PLAN_LOADED_BYTES + ACTING_STEPS * WORK_PAGE_STEP_BYTES];
    work_page_plan_loaded header = {.step_count = ACTING_STEPS, .screen_count = 2u, .job = WORK_PAGE_JOB_PREPARE, .own_test = own_test};
    const work_page_step steps[ACTING_STEPS] = {{.wait_ms = PAGE_BENCH_WAIT_MS, .kind = WORK_PAGE_STEP_OPEN},
                                                {.wait_ms = PAGE_BENCH_WAIT_MS, .kind = WORK_PAGE_STEP_CLICK, .control = 1u},
                                                {.wait_ms = PAGE_BENCH_WAIT_MS, .kind = WORK_PAGE_STEP_CLICK, .control = 2u}};
    memset(header.plan_hash, ACTING_PLAN, sizeof header.plan_hash);
    memset(header.site_hash, PAGE_BENCH_SITE, sizeof header.site_hash);
    header.screen_controls[0] = 3u;
    header.screen_controls[1] = 3u;
    memcpy(bytes, &header, sizeof header);
    memcpy(bytes + sizeof header, steps, sizeof steps);
    return page_bench_event(WORK_PAGE_PLAN_LOADED, bytes, sizeof bytes) == EVTEST_OK;
}

bool acting_give(uint8_t given, int64_t after_s) {
    work_run_yes_set event = {.given_time_us = page_bench_now() + after_s * ACTING_USEC, .person_id = 4u, .given = given, .sender = WORK_SENT_BY_HOST};
    event.end_time_us = event.given_time_us + (int64_t)ACTING_YES_S * ACTING_USEC;
    memset(event.plan_hash, ACTING_PLAN, sizeof event.plan_hash);
    memset(event.site_hash, PAGE_BENCH_SITE, sizeof event.site_hash);
    memset(event.text_hash, ACTING_CONTENT, sizeof event.text_hash);
    site_rest_site_key(PAGE_BENCH_SITE_ID, event.site_key);
    return page_bench_event(WORK_RUN_YES_SET, &event, sizeof event) == EVTEST_OK;
}

bool acting_ready(void) {
    return page_bench_open_unreleased() && acting_load(1u) && acting_give(1u, 0);
}

bool acting_start(void) {
    return acting_ready() && page_bench_want(ACTING_PLAN) == EVTEST_OK && page_bench_state()->active == 1u;
}

bool acting_step(void) {
    const page_run_spot spot = page_bench_link();
    switch (page_bench_state()->page_state) {
    case WORK_PAGE_STATE_LOADING:
    case WORK_PAGE_STATE_LOOK:
        return page_bench_answer(PAGEREAD_YES) == EVTEST_OK;
    case WORK_PAGE_STATE_FIND:
    case WORK_PAGE_STATE_SPOT:
    case WORK_PAGE_STATE_SPOT_AGAIN:
        return page_bench_found(PAGEREAD_YES, &spot) == EVTEST_OK;
    case WORK_PAGE_STATE_CLICK:
        return page_bench_taken() == EVTEST_OK;
    default:
        return page_bench_next() == EVTEST_OK;
    }
}

bool acting_reach(uint8_t page_state) {
    bool good = acting_start();
    for (uint32_t idx = 0u; idx < ACTING_WALK && good && page_bench_state()->page_state != page_state; idx++) {
        good = acting_step() && page_bench_state()->active == 1u;
    }
    return good && page_bench_state()->page_state == page_state;
}

bool acting_clicked(work_guest_click_wanted *click) {
    return page_bench_said(WORK_GUEST_CLICK_WANTED, click, sizeof *click);
}
