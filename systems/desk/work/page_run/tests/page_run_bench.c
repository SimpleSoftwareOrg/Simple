#include <string.h>

#include "systems/desk/work/page_run/tests/page_run_bench.h"

enum { PAGE_BENCH_AREA = 262144, PAGE_BENCH_JOURNAL = 1048576, PAGE_BENCH_STEP = 65536 };

static _Alignas(8) unsigned char page_bench_area[PAGE_BENCH_AREA];
static _Alignas(8) unsigned char page_bench_journal[PAGE_BENCH_JOURNAL];
static page_run_state page_bench_page;
static run_state page_bench_run;
static site_rest_state page_bench_rest;
static run_yes_state page_bench_yes;
static evtest_kit page_bench_evkit;
static const int64_t page_bench_begin_us = INT64_C(1700000000000000);
static int64_t page_bench_time_us;

static const ev_entry *const page_bench_foreign_entries[] = {
    &guest_console_unlocked_entry, &guest_monitor_up_entry, &clock_tick_entry, &clock_wake_entry,
};

static const ev_catalog page_bench_foreign = {.name = "desk.foreign", .scope = EV_SCOPE_FOREIGN, .entries = page_bench_foreign_entries, .entry_count = 4};

static const ev_bind page_bench_page_binds[] = {
    {0, WORK_GUEST_CONSOLE_LOCKED}, {1, WORK_GUEST_MONITOR_DOWN}, {2, WORK_GUEST_VM_EVENT}, {3, PAGE_BENCH_TICK}, {4, PAGE_BENCH_WAKE},
    {5, WORK_GUEST_INPUT_DONE}, {6, WORK_GUEST_INPUT_REFUSED}, {7, WORK_GUEST_KEY_WANTED}, {8, WORK_GUEST_CLICK_WANTED},
};

static const ev_bind page_bench_run_binds[] = {
    {0, WORK_GUEST_CLICK_WANTED}, {1, WORK_GUEST_TYPE_WANTED}, {2, WORK_GUEST_KEY_WANTED}, {3, WORK_GUEST_SCREEN_WANTED},
    {4, WORK_GUEST_INPUT_REFUSED}, {5, WORK_GUEST_SCREEN_FRAME}, {6, WORK_GUEST_SCREEN_REFUSED}, {7, WORK_GUEST_CONSOLE_LOCKED},
    {8, PAGE_BENCH_UNLOCKED}, {9, WORK_GUEST_MOVE_WANTED}, {10, WORK_GUEST_INPUT_DONE}, {11, WORK_GUEST_MONITOR_DOWN},
    {12, WORK_GUEST_VM_EVENT}, {13, PAGE_BENCH_MONITOR_UP}, {14, PAGE_BENCH_TICK}, {15, PAGE_BENCH_WAKE}, {16, WORK_GUEST_BLOB_TYPE_WANTED},
};

static const ev_bind page_bench_rest_binds[] = {{0, PAGE_BENCH_TICK}};

static const ev_instance page_bench_instances[] = {
    {.module = &page_run_module, .state = &page_bench_page, .state_bytes = sizeof page_bench_page, .binds = page_bench_page_binds, .bind_count = 9},
    {.module = &run_module, .state = &page_bench_run, .state_bytes = sizeof page_bench_run, .binds = page_bench_run_binds, .bind_count = 17},
    {.module = &site_rest_module, .state = &page_bench_rest, .state_bytes = sizeof page_bench_rest, .binds = page_bench_rest_binds, .bind_count = 1},
    {.module = &run_yes_module, .state = &page_bench_yes, .state_bytes = sizeof page_bench_yes},
};

static const ev_subsystem page_bench_subsystem = {.name = "work", .catalog = &work_catalog, .instances = page_bench_instances, .instance_count = 4};

static const ev_kind_ref page_bench_inputs[] = {
    {WORK_PAGE_PLAN_LOADED, &work_page_plan_loaded_entry},
    {WORK_SITE_START_ALLOWED, &work_site_start_allowed_entry},
    {WORK_PAGE_ANSWERED, &pageread_done_entry},
    {WORK_RUN_STARTED, &work_run_started_entry},
    {WORK_RUN_ENDED, &work_run_ended_entry},
    {WORK_PERSON_NEEDED, &work_person_needed_entry},
    {WORK_SITE_CLEARED, &work_site_cleared_entry},
    {WORK_SITE_LOOKING_SET, &work_site_looking_set_entry},
    {WORK_RUN_STOP_WANTED, &work_run_stop_wanted_entry},
    {WORK_RUN_YES_SET, &work_run_yes_set_entry},
    {WORK_YES_ANSWERED, &work_yes_answered_entry},
    {WORK_GUEST_CONSOLE_LOCKED, &work_guest_console_locked_entry},
    {WORK_GUEST_MONITOR_DOWN, &work_guest_monitor_down_entry},
    {WORK_GUEST_VM_EVENT, &work_guest_vm_event_entry},
    {PAGE_BENCH_TICK, &clock_tick_entry},
    {WORK_PAGE_RELEASED, &work_page_released_entry},
    {WORK_PAGE_LINK_WRITTEN, &work_page_link_written_entry},
    {WORK_GUEST_INPUT_DONE, &work_guest_input_done_entry},
    {WORK_GUEST_INPUT_REFUSED, &work_guest_input_refused_entry},
};

bool page_bench_open_unreleased(void) {
    evtest_config config = {.system_name = "desk", .subsystem = &page_bench_subsystem, .foreign = &page_bench_foreign, .module = "work.page_run",
                            .area = page_bench_area, .area_bytes = sizeof page_bench_area, .system_number = 1};
    evtest_kit_config extra = {.journal = page_bench_journal, .journal_bytes = sizeof page_bench_journal, .step_bytes = PAGE_BENCH_STEP,
                               .inputs = page_bench_inputs, .input_count = sizeof page_bench_inputs / sizeof page_bench_inputs[0]};
    memset(&page_bench_page, 0, sizeof page_bench_page);
    memset(&page_bench_run, 0, sizeof page_bench_run);
    memset(&page_bench_rest, 0, sizeof page_bench_rest);
    memset(&page_bench_yes, 0, sizeof page_bench_yes);
    page_bench_time_us = page_bench_begin_us;
    return evtest_kit_open(&page_bench_evkit, &config, &extra, NULL) == EVTEST_OK;
}

bool page_bench_open(void) {
    return page_bench_open_unreleased() && page_bench_looking(PAGE_BENCH_SITE, 1u, WORK_SENT_BY_HOST) == EVTEST_OK;
}

int64_t page_bench_now(void) {
    return page_bench_time_us;
}

void page_bench_clock(int64_t seconds) {
    page_bench_time_us += seconds * 1000000;
}

evtest_kit *page_bench_kit(void) {
    return &page_bench_evkit;
}

const page_run_state *page_bench_state(void) {
    return &page_bench_page;
}

evtest_rc page_bench_event(uint16_t kind, const void *payload, uint32_t len) {
    evtest_event event = {.kind = kind, .len = len, .payload = payload, .time_us = page_bench_time_us, .stored = true};
    return evtest_kit_step(&page_bench_evkit, &event);
}

page_bench_plan page_bench_usual(void) {
    return (page_bench_plan){.plan_seed = PAGE_BENCH_PLAN, .site_seed = PAGE_BENCH_SITE, .job = WORK_PAGE_JOB_CHECK_SIGNED_IN,
                             .kind = WORK_PAGE_STEP_OPEN, .controls = 3u, .steps = 1u, .own_test = 1u};
}

evtest_rc page_bench_load(const page_bench_plan *plan) {
    _Alignas(8) unsigned char bytes[WORK_PAGE_PLAN_LOADED_BYTES + 2 * WORK_PAGE_STEP_BYTES];
    work_page_plan_loaded header = {.step_count = plan->steps, .screen_count = 2u, .job = plan->job, .own_test = plan->own_test};
    work_page_step steps[2] = {{.wait_ms = PAGE_BENCH_WAIT_MS, .kind = plan->kind, .screen = 0u},
                               {.wait_ms = PAGE_BENCH_WAIT_MS, .kind = plan->kind, .screen = 1u}};
    memset(header.plan_hash, plan->plan_seed, sizeof header.plan_hash);
    memset(header.site_hash, plan->site_seed, sizeof header.site_hash);
    header.screen_controls[0] = plan->controls;
    header.screen_controls[1] = plan->controls;
    memcpy(bytes, &header, sizeof header);
    memcpy(bytes + sizeof header, steps, sizeof steps);
    return page_bench_event(WORK_PAGE_PLAN_LOADED, bytes, WORK_PAGE_PLAN_LOADED_BYTES + (uint32_t)plan->steps * WORK_PAGE_STEP_BYTES);
}

evtest_rc page_bench_looking(uint8_t site_seed, uint8_t released, uint8_t sender) {
    work_site_looking_set event = {.changed_time_us = page_bench_time_us, .person_id = 4u, .released = released, .sender = sender};
    site_rest_site_key(PAGE_BENCH_SITE_ID, event.site_key);
    memset(event.site_hash, site_seed, sizeof event.site_hash);
    return page_bench_event(WORK_SITE_LOOKING_SET, &event, sizeof event);
}

bool page_bench_may_look(void) {
    uint8_t site_key[WORK_HASH_BYTES];
    site_rest_site_key(PAGE_BENCH_SITE_ID, site_key);
    return site_rest_site_looking(&page_bench_rest, site_key, page_bench_page.active_site_hash);
}

evtest_rc page_bench_want(uint8_t plan_seed) {
    work_site_start_allowed event = {.site_id = PAGE_BENCH_SITE_ID};
    memset(event.job_id, 1, sizeof event.job_id);
    memset(event.pub_id, 2, sizeof event.pub_id);
    memset(event.content_hash, 3, sizeof event.content_hash);
    memset(event.playbook_hash, plan_seed, sizeof event.playbook_hash);
    return page_bench_event(WORK_SITE_START_ALLOWED, &event, sizeof event);
}

evtest_rc page_bench_answer_num(uint64_t request_num, uint8_t outcome) {
    pageread_done done = {.request_num = request_num, .outcome = outcome};
    return page_bench_event(WORK_PAGE_ANSWERED, &done, sizeof done);
}

evtest_rc page_bench_answer(uint8_t outcome) {
    return page_bench_answer_num(page_bench_page.open_num, outcome);
}

evtest_rc page_bench_released_num(uint64_t request_num) {
    work_page_released released = {.request_num = request_num, .run_id = page_bench_page.run_id};
    return page_bench_event(WORK_PAGE_RELEASED, &released, sizeof released);
}

evtest_rc page_bench_released(void) {
    return page_bench_released_num(page_bench_page.open_num);
}

evtest_rc page_bench_written_num(uint64_t request_num, uint8_t answer) {
    work_page_link_written written = {.request_num = request_num, .run_id = page_bench_page.run_id, .answer = answer};
    return page_bench_event(WORK_PAGE_LINK_WRITTEN, &written, sizeof written);
}

evtest_rc page_bench_written(uint8_t answer) {
    return page_bench_written_num(page_bench_page.open_num, answer);
}

evtest_rc page_bench_taken(void) {
    work_guest_input_done done = {.request_id = 1u};
    return page_bench_event(WORK_GUEST_INPUT_DONE, &done, sizeof done);
}

evtest_rc page_bench_not_taken(uint16_t reason) {
    work_guest_input_refused refused = {.reason = reason};
    return page_bench_event(WORK_GUEST_INPUT_REFUSED, &refused, sizeof refused);
}

page_run_spot page_bench_link(void) {
    return (page_run_spot){.left = 100, .top = 200, .width = 240, .height = 40, .point_x = 220u, .point_y = 220u};
}

evtest_rc page_bench_found(uint8_t outcome, const page_run_spot *spot) {
    pageread_done done = {.request_num = page_bench_page.open_num, .outcome = outcome, .box_left = spot->left, .box_top = spot->top,
                          .box_width = spot->width, .box_height = spot->height, .point_x = spot->point_x, .point_y = spot->point_y};
    return page_bench_event(WORK_PAGE_ANSWERED, &done, sizeof done);
}

evtest_rc page_bench_ticks(uint32_t count) {
    clock_tick tick = {0};
    evtest_rc result = EVTEST_OK;
    for (uint32_t idx = 0; idx < count && result == EVTEST_OK; idx++) {
        result = page_bench_event(PAGE_BENCH_TICK, &tick, sizeof tick);
    }
    return result;
}

evtest_rc page_bench_clear(uint16_t site_id) {
    work_site_cleared cleared = {.cleared_time_us = 1, .person_id = 4u};
    site_rest_site_key(site_id, cleared.site_key);
    return page_bench_event(WORK_SITE_CLEARED, &cleared, sizeof cleared);
}

evtest_rc page_bench_restart(void) {
    return evtest_kit_start(&page_bench_evkit, 2u, page_bench_time_us);
}

bool page_bench_start(void) {
    page_bench_plan plan = page_bench_usual();
    return page_bench_open() && page_bench_load(&plan) == EVTEST_OK && page_bench_want(PAGE_BENCH_PLAN) == EVTEST_OK;
}

evtest_rc page_bench_next(void) {
    page_run_spot link = page_bench_link();
    switch (page_bench_page.page_state) {
    case WORK_PAGE_STATE_RELEASE_FIRST:
        return page_bench_released();
    case WORK_PAGE_STATE_LINK:
        return page_bench_written(WORK_PAGE_LINK_GOOD);
    case WORK_PAGE_STATE_START_PAGE:
    case WORK_PAGE_STATE_START_CLICK:
        return page_bench_taken();
    case WORK_PAGE_STATE_START_FIND:
    case WORK_PAGE_STATE_START_LOOK:
    case WORK_PAGE_STATE_START_LOOK_AGAIN:
        return page_bench_found(PAGEREAD_YES, &link);
    default:
        return page_bench_ticks(PAGE_RUN_LOOK_PAUSE_TICKS);
    }
}

static bool page_bench_walk(uint8_t page_state) {
    bool good = true;
    for (uint32_t idx = 0; idx < PAGE_BENCH_OPENING_STATES && good && page_bench_page.page_state != page_state; idx++) {
        good = page_bench_next() == EVTEST_OK && page_bench_page.active == 1u;
    }
    return good && page_bench_page.page_state == page_state;
}

bool page_bench_through(void) {
    return page_bench_walk(WORK_PAGE_STATE_LOADING);
}

bool page_bench_begin(void) {
    return page_bench_start() && page_bench_through();
}

static bool page_bench_look_to(uint8_t page_state) {
    if (page_state == WORK_PAGE_STATE_LOAD_PAUSE) {
        return page_bench_answer(PAGEREAD_NONE) == EVTEST_OK;
    }
    if (page_state == WORK_PAGE_STATE_LOOK_PAUSE) {
        return page_bench_answer(PAGEREAD_YES) == EVTEST_OK;
    }
    return page_state != WORK_PAGE_STATE_LOOK ||
           (page_bench_answer(PAGEREAD_YES) == EVTEST_OK && page_bench_ticks(PAGE_RUN_LOOK_PAUSE_TICKS) == EVTEST_OK);
}

bool page_bench_reach(uint8_t page_state) {
    bool in_opening = page_state > WORK_PAGE_STATE_LOOK;
    return page_bench_start() && page_bench_walk(in_opening ? page_state : WORK_PAGE_STATE_LOADING) && page_bench_look_to(page_state) &&
           page_bench_page.active == 1u && page_bench_page.page_state == page_state;
}

bool page_bench_releases(uint8_t tries) {
    return page_bench_page.active == 0u && page_bench_page.ending == 1u && page_bench_page.page_state == WORK_PAGE_STATE_RELEASES &&
           page_bench_page.open_num != 0u && page_bench_page.release_tries == tries && page_bench_run.page_active == 1u;
}

bool page_bench_settled(void) {
    return page_bench_page.active == 0u && page_bench_page.ending == 0u && page_bench_page.page_state == WORK_PAGE_STATE_IDLE &&
           page_bench_page.open_num == 0u && page_bench_run.page_active == 0u;
}

uint32_t page_bench_count(void) {
    return evtest_output_count(&page_bench_evkit.bench);
}

bool page_bench_said(uint16_t kind, void *event, uint32_t bytes) {
    for (uint32_t idx = 0; idx < page_bench_count(); idx++) {
        ev_head head;
        const unsigned char *payload = NULL;
        if (evtest_output(&page_bench_evkit.bench, idx, &head, &payload) && head.kind == kind && head.len == bytes) {
            memcpy(event, payload, bytes);
            return true;
        }
    }
    return false;
}

bool page_bench_rejected(uint16_t reason) {
    work_rejected event;
    return page_bench_said(WORK_REJECTED, &event, sizeof event) && event.reason == reason && event.run_id == 0u && page_bench_count() == 1u;
}

bool page_bench_ended(uint8_t result, uint8_t stop_reason, uint8_t next_action) {
    work_run_ended event;
    return page_bench_said(WORK_RUN_ENDED, &event, sizeof event) && event.result == result && event.stop_reason == stop_reason &&
           event.next_action == next_action && page_bench_page.active == 0u;
}

bool page_bench_stopped(uint8_t why, uint8_t outcome) {
    work_page_stopped event;
    return page_bench_said(WORK_PAGE_STOPPED, &event, sizeof event) && event.why == why && event.outcome == outcome;
}
