#include <stdlib.h>
#include <string.h>

#include "systems/desk/work/page_run/tests/page_run_bench.h"

enum { PAGE_FUZZ_EVENTS = 40, PAGE_FUZZ_KINDS = 11 };

typedef struct page_fuzz_seen {
    uint32_t started;
    uint32_t ended;
    uint32_t asked;
    uint32_t stopped;
} page_fuzz_seen;

int LLVMFuzzerTestOneInput(const uint8_t *data, size_t size);

static void page_fuzz_require(bool holds) {
    if (!holds) abort();
}

static evtest_rc page_fuzz_load(uint8_t choice) {
    page_bench_plan plan = page_bench_usual();
    plan.controls = choice % 70u;
    plan.steps = 1u + (choice & 1u);
    plan.site_seed = PAGE_BENCH_SITE + (choice >> 7u);
    plan.own_test = (choice >> 6u) & 1u;
    return page_bench_load(&plan);
}

static evtest_rc page_fuzz_person(uint8_t choice) {
    work_run_stop_wanted wanted = {.reason = WORK_STOP_REQ_NOT_ALLOWED};
    work_guest_console_locked locked;
    memset(&locked, 0, sizeof locked);
    if ((choice & 1u) != 0u) return page_bench_event(WORK_RUN_STOP_WANTED, &wanted, sizeof wanted);
    return page_bench_event(WORK_GUEST_CONSOLE_LOCKED, &locked, sizeof locked);
}

static evtest_rc page_fuzz_guest(uint8_t choice) {
    work_guest_monitor_down down = {.session_num = 1u, .reason = 1u};
    work_guest_vm_event event = {.session_num = 1u, .kind = GUEST_VM_STOP};
    if ((choice & 1u) != 0u) return page_bench_event(WORK_GUEST_MONITOR_DOWN, &down, sizeof down);
    return page_bench_event(WORK_GUEST_VM_EVENT, &event, sizeof event);
}

static evtest_rc page_fuzz_looking(uint8_t choice) {
    return page_bench_looking(PAGE_BENCH_SITE + (choice & 1u), (choice >> 1u) & 1u, WORK_SENT_BY_HOST + ((choice >> 2u) & 1u));
}

static evtest_rc page_fuzz_outside(uint8_t kind, uint8_t choice) {
    switch (kind) {
    case 7: return page_bench_restart();
    case 8: return page_bench_clear(PAGE_BENCH_SITE_ID);
    case 9: return page_fuzz_looking(choice);
    default: return page_bench_answer(PAGEREAD_YES);
    }
}

static evtest_rc page_fuzz_send(uint8_t kind, uint8_t choice) {
    switch (kind % PAGE_FUZZ_KINDS) {
    case 0: return page_fuzz_load(choice);
    case 1: return page_bench_want(PAGE_BENCH_PLAN);
    case 2: return page_bench_answer(1u + choice % PAGEREAD_BAD_REQUEST);
    case 3: return page_bench_answer_num(choice, PAGEREAD_YES);
    case 4: return page_bench_ticks(1u);
    case 5: return page_fuzz_person(choice);
    case 6: return page_fuzz_guest(choice);
    default: return page_fuzz_outside(kind % PAGE_FUZZ_KINDS, choice);
    }
}

static void page_fuzz_count(page_fuzz_seen *seen) {
    work_page_run_started started;
    work_run_ended ended;
    work_page_asked asked;
    work_page_stopped stopped;
    seen->started = page_bench_said(WORK_PAGE_RUN_STARTED, &started, sizeof started);
    seen->ended = page_bench_said(WORK_RUN_ENDED, &ended, sizeof ended);
    seen->asked = page_bench_said(WORK_PAGE_ASKED, &asked, sizeof asked);
    seen->stopped = page_bench_said(WORK_PAGE_STOPPED, &stopped, sizeof stopped);
}

static void page_fuzz_check(uint32_t before) {
    const page_run_state *state = page_bench_state();
    page_fuzz_seen seen;
    page_fuzz_count(&seen);
    page_fuzz_require(before + seen.started == seen.ended + state->active);
    page_fuzz_require(seen.stopped <= seen.ended);
    page_fuzz_require(seen.asked == 0u || state->active != 0u);
    page_fuzz_require(state->active == 0u || page_bench_may_look());
    page_fuzz_require(seen.started == 0u || state->own_test != 0u);
    page_fuzz_require(state->active != 0u || state->open_num == 0u);
    page_fuzz_require(state->open_num == 0u || state->open_num == state->last_num);
    page_fuzz_require(state->page_state <= WORK_PAGE_STATE_LOOK);
    page_fuzz_require((state->active != 0u) == (state->page_state != WORK_PAGE_STATE_IDLE));
}

int LLVMFuzzerTestOneInput(const uint8_t *data, size_t size) {
    page_bench_plan plan = page_bench_usual();
    page_fuzz_require(page_bench_open() && page_bench_load(&plan) == EVTEST_OK);
    for (size_t offset = 0; offset + 2u <= size && offset < 2u * PAGE_FUZZ_EVENTS; offset += 2u) {
        uint32_t before = page_bench_state()->active;
        evtest_rc result = page_fuzz_send(data[offset], data[offset + 1u]);
        page_fuzz_require(result == EVTEST_OK || result == EVTEST_INVALID);
        if (result == EVTEST_OK) page_fuzz_check(before);
    }
    return 0;
}
