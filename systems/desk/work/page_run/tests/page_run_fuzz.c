#include <stdlib.h>
#include <string.h>

#include "systems/desk/work/page_run/tests/page_run_acting.h"

enum { PAGE_FUZZ_EVENTS = 60, PAGE_FUZZ_KINDS = 19 };

typedef struct page_fuzz_before {
    uint32_t active;
    uint32_t ending;
    uint8_t page_state;
    page_run_spot spot;
} page_fuzz_before;

typedef struct page_fuzz_seen {
    uint32_t started;
    uint32_t ended;
    uint32_t asked;
    uint32_t stopped;
} page_fuzz_seen;

static page_run_spot page_fuzz_seen_link;
static bool page_fuzz_taken_back;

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

static evtest_rc page_fuzz_yes(uint8_t choice) {
    uint8_t given = choice % 4u != 0u ? 1u : 0u;
    if (!acting_give(given, 0)) return EVTEST_INVALID;
    page_fuzz_taken_back = given == 0u;
    return EVTEST_OK;
}

static evtest_rc page_fuzz_acting(uint8_t kind, uint8_t choice) {
    if (kind == 16u) return page_fuzz_yes(choice);
    if (kind == 17u) return acting_load(1u) ? EVTEST_OK : EVTEST_INVALID;
    page_bench_clock((int64_t)choice * 4 - 40);
    return page_bench_ticks(1u);
}

static evtest_rc page_fuzz_outside(uint8_t kind, uint8_t choice) {
    switch (kind) {
    case 7: return page_bench_restart();
    case 8: return page_bench_clear(PAGE_BENCH_SITE_ID);
    case 9: return page_fuzz_looking(choice);
    default: return page_bench_answer(PAGEREAD_YES);
    }
}

static evtest_rc page_fuzz_link(uint8_t choice) {
    page_run_spot link = page_bench_link();
    link.left += choice % 8u == 4u ? 1 : 0;
    link.height += choice % 8u == 5u ? 1 : 0;
    link.point_x = (uint16_t)(link.point_x + (choice % 8u == 6u ? 1u : 0u));
    page_fuzz_seen_link = link;
    return page_bench_found(choice % 8u == 7u ? PAGEREAD_NO : PAGEREAD_YES, &link);
}

static evtest_rc page_fuzz_opening(uint8_t kind, uint8_t choice) {
    switch (kind) {
    case 11: return (choice & 7u) == 0u ? page_bench_released_num(choice) : page_bench_released();
    case 12: return page_bench_written((choice & 7u) == 0u ? 1u + (choice >> 3u) % WORK_PAGE_LINK_MAX : WORK_PAGE_LINK_GOOD);
    case 13: return page_bench_taken();
    case 14: return page_bench_not_taken(1u + choice % GUEST_REFUSE_CAP_SITES);
    default: return page_fuzz_link(choice);
    }
}

static evtest_rc page_fuzz_send(uint8_t kind, uint8_t choice) {
    if (kind % PAGE_FUZZ_KINDS > 15u) return page_fuzz_acting(kind % PAGE_FUZZ_KINDS, choice);
    if (kind % PAGE_FUZZ_KINDS > 10u) return page_fuzz_opening(kind % PAGE_FUZZ_KINDS, choice);
    switch (kind % PAGE_FUZZ_KINDS) {
    case 0: return page_fuzz_load(choice);
    case 1: return page_bench_want((choice & 1u) != 0u ? ACTING_PLAN : PAGE_BENCH_PLAN);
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

static bool page_fuzz_acts(const page_run_state *state) {
    for (uint32_t idx = 0u; idx < state->step_count; idx++) {
        if (state->steps[idx].kind != WORK_PAGE_STEP_OPEN) return true;
    }
    return false;
}

static void page_fuzz_check_click(const page_fuzz_before *before) {
    const page_run_state *state = page_bench_state();
    bool opens = before->page_state == WORK_PAGE_STATE_START_LOOK_AGAIN && state->page_state == WORK_PAGE_STATE_START_CLICK;
    bool acts = before->page_state == WORK_PAGE_STATE_SPOT_AGAIN && state->page_state == WORK_PAGE_STATE_CLICK;
    page_fuzz_require(opens || (acts && page_fuzz_acts(state)));
    page_fuzz_require(!page_fuzz_acts(state) || (!page_fuzz_taken_back && page_bench_now() < state->yes_end_us));
    page_fuzz_require(!page_fuzz_acts(state) || (state->yes_held & (1u << (opens ? WORK_YES_BEFORE_OPEN : WORK_YES_BEFORE_CHANGE))) != 0u);
}

static void page_fuzz_check_acts(const page_fuzz_before *before) {
    const page_run_state *state = page_bench_state();
    work_guest_key_wanted key;
    work_guest_click_wanted click;
    if (page_bench_said(WORK_GUEST_KEY_WANTED, &key, sizeof key)) {
        page_fuzz_require(before->page_state == WORK_PAGE_STATE_LINK && state->page_state == WORK_PAGE_STATE_START_PAGE);
        page_fuzz_require(key.key_code == GUEST_KEY_HOME && key.modifiers == GUEST_MOD_ALT && state->active != 0u);
    }
    if (page_bench_said(WORK_GUEST_CLICK_WANTED, &click, sizeof click)) {
        page_fuzz_check_click(before);
        page_fuzz_require(click.pos_x == before->spot.point_x && click.pos_y == before->spot.point_y);
        page_fuzz_require(memcmp(&before->spot, &page_fuzz_seen_link, sizeof page_fuzz_seen_link) == 0 && click.flags == 0u);
    }
}

static void page_fuzz_check_ending(const page_fuzz_before *before) {
    const page_run_state *state = page_bench_state();
    work_page_release_wanted wanted;
    page_fuzz_require(state->active == 0u || state->ending == 0u);
    page_fuzz_require((state->ending != 0u) == (state->page_state == WORK_PAGE_STATE_RELEASES));
    page_fuzz_require(state->ending == 0u || (state->open_num != 0u && state->release_tries >= 1u && state->release_tries <= PAGE_RUN_RELEASE_TRIES));
    page_fuzz_require(state->ending == 0u || page_bench_releases(state->release_tries));
    if (page_bench_said(WORK_PAGE_RELEASE_WANTED, &wanted, sizeof wanted)) {
        page_fuzz_require(wanted.request_num == state->open_num && wanted.state == state->page_state);
        page_fuzz_require(before->page_state <= WORK_PAGE_STATE_START_CLICK);
    }
}

static void page_fuzz_check(const page_fuzz_before *before) {
    const page_run_state *state = page_bench_state();
    page_fuzz_seen seen;
    page_fuzz_count(&seen);
    page_fuzz_require(before->active + seen.started == seen.ended + state->active);
    page_fuzz_require(seen.started == 0u || (before->ending == 0u && state->own_test != 0u));
    page_fuzz_require(seen.stopped <= seen.ended);
    page_fuzz_require(seen.asked == 0u || state->active != 0u);
    page_fuzz_require(state->active == 0u || page_fuzz_acts(state) || page_bench_may_look());
    page_fuzz_require(state->active != 0u || state->ending != 0u || state->open_num == 0u);
    page_fuzz_require(state->open_num == 0u || state->open_num == state->last_num);
    page_fuzz_require((state->active != 0u || state->ending != 0u) == (state->page_state != WORK_PAGE_STATE_IDLE));
}

static bool page_fuzz_event(uint8_t kind, uint8_t choice) {
    const page_run_state *state = page_bench_state();
    page_fuzz_before before = {.active = state->active, .ending = state->ending, .page_state = state->page_state, .spot = state->spot};
    evtest_rc result = page_fuzz_send(kind, choice);
    page_fuzz_require(result == EVTEST_OK || result == EVTEST_INVALID);
    if (result == EVTEST_OK) {
        page_fuzz_check(&before);
        page_fuzz_check_acts(&before);
        page_fuzz_check_ending(&before);
    }
    return result == EVTEST_OK;
}

static bool page_fuzz_begin(uint8_t choice) {
    static const uint8_t states[] = {
        WORK_PAGE_STATE_IDLE, WORK_PAGE_STATE_LOADING, WORK_PAGE_STATE_LOOK, WORK_PAGE_STATE_RELEASE_FIRST, WORK_PAGE_STATE_LINK,
        WORK_PAGE_STATE_START_PAGE, WORK_PAGE_STATE_START_FIND, WORK_PAGE_STATE_START_LOOK, WORK_PAGE_STATE_START_LOOK_AGAIN,
        WORK_PAGE_STATE_START_CLICK,
    };
    static const uint8_t acting[] = {
        WORK_PAGE_STATE_START_LOOK_AGAIN, WORK_PAGE_STATE_FIND, WORK_PAGE_STATE_SPOT, WORK_PAGE_STATE_SPOT_PAUSE, WORK_PAGE_STATE_SPOT_AGAIN,
        WORK_PAGE_STATE_CLICK,
    };
    uint8_t place = choice % (sizeof states + sizeof acting);
    page_fuzz_taken_back = false;
    if (place >= sizeof states) return acting_reach(acting[place - sizeof states]);
    uint8_t page_state = states[place];
    page_bench_plan plan = page_bench_usual();
    if (page_state != WORK_PAGE_STATE_IDLE) return page_bench_reach(page_state);
    return page_bench_open() && page_bench_load(&plan) == EVTEST_OK;
}

int LLVMFuzzerTestOneInput(const uint8_t *data, size_t size) {
    if (size == 0u) return 0;
    page_fuzz_require(page_fuzz_begin(data[0]));
    for (size_t offset = 1; offset + 2u <= size && offset < 2u * PAGE_FUZZ_EVENTS; offset += 2u) {
        (void)page_fuzz_event(data[offset], data[offset + 1u]);
    }
    return 0;
}
