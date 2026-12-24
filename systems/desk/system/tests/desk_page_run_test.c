#include <string.h>

#include "ctest/ctest.h"
#include "lib/mod/pageread/catalog/pageread_catalog.h"
#include "systems/desk/system/tests/desk_sys_kit.h"

enum {
    PAGE_SYS_SITE_ONE = 1,
    PAGE_SYS_SITE_TWO = 2,
    PAGE_SYS_PICTURES = 17,
    PAGE_SYS_PLAN = 60,
    PAGE_SYS_SITE_HASH = 90,
    PAGE_SYS_PERSON = 7,
    PAGE_SYS_OPENING = 12
};

static desk_sys_kit page_sys_kit;
static _Alignas(8) unsigned char page_sys_buf[1024];

static bool page_sys_load_pictures(void) {
    work_playbook_loaded header = {.wait_budget_ticks = 100u, .step_cap = 16u, .step_count = 2u, .gate_step = 1u};
    work_step steps[2] = {{.kind = WORK_STEP_WAIT, .flags = WORK_STEP_FLAG_PREVIEW, .cap_ticks = 10u, .pos_x = 9u, .pos_y = 9u},
                          {.kind = WORK_STEP_CLICK, .flags = WORK_STEP_FLAG_SUBMIT, .cap_ticks = 10u, .pos_x = 9u, .pos_y = 9u}};
    desk_sys_kit_fill(header.playbook_hash, WORK_HASH_BYTES, PAGE_SYS_PICTURES);
    uint32_t bytes = run_pack_playbook(&header, steps, page_sys_buf, sizeof page_sys_buf);
    return bytes != 0u && desk_sys_kit_step(&page_sys_kit, WORK_PLAYBOOK_LOADED, page_sys_buf, bytes);
}

static bool page_sys_load_page(uint8_t site_seed) {
    work_page_plan_loaded header = {.step_count = 1u, .screen_count = 1u, .job = WORK_PAGE_JOB_CHECK_SIGNED_IN, .own_test = 1u};
    work_page_step step = {.wait_ms = 5000u, .kind = WORK_PAGE_STEP_OPEN};
    desk_sys_kit_fill(header.plan_hash, WORK_HASH_BYTES, PAGE_SYS_PLAN);
    desk_sys_kit_fill(header.site_hash, WORK_HASH_BYTES, site_seed);
    header.screen_controls[0] = 2u;
    memcpy(page_sys_buf, &header, sizeof header);
    memcpy(page_sys_buf + sizeof header, &step, sizeof step);
    return desk_sys_kit_step(&page_sys_kit, WORK_PAGE_PLAN_LOADED, page_sys_buf, sizeof header + sizeof step);
}

static bool page_sys_release(uint16_t site_id) {
    work_site_looking_set event = {.changed_time_us = page_sys_kit.time_us, .person_id = PAGE_SYS_PERSON, .released = 1u, .sender = WORK_SENT_BY_HOST};
    site_rest_site_key(site_id, event.site_key);
    desk_sys_kit_fill(event.site_hash, WORK_HASH_BYTES, PAGE_SYS_SITE_HASH);
    return desk_sys_kit_step(&page_sys_kit, WORK_SITE_LOOKING_SET, &event, sizeof event);
}

static bool page_sys_open(void) {
    work_site_rest_set rest = {.warning_rest_s = 3600u, .other_rest_s = 0u, .run_gap_s = 0u};
    return desk_sys_kit_open(&page_sys_kit) && desk_sys_kit_unlock_site(&page_sys_kit, PAGE_SYS_SITE_ONE, PAGE_SYS_PICTURES) &&
           desk_sys_kit_configure_guest(&page_sys_kit, 32u, 5u, 2u) &&
           desk_sys_kit_step(&page_sys_kit, WORK_SITE_REST_SET, &rest, sizeof rest) && page_sys_load_pictures() &&
           page_sys_load_page(PAGE_SYS_SITE_HASH) && page_sys_release(PAGE_SYS_SITE_ONE) && page_sys_release(PAGE_SYS_SITE_TWO);
}

static bool page_sys_want(uint16_t site_id, uint8_t hash_seed) {
    work_run_wanted wanted = {.site_id = site_id};
    desk_sys_kit_fill(wanted.job_id, WORK_JOB_ID_BYTES, 1u);
    desk_sys_kit_fill(wanted.pub_id, WORK_PUB_ID_BYTES, 2u);
    desk_sys_kit_fill(wanted.playbook_hash, WORK_HASH_BYTES, hash_seed);
    return desk_sys_kit_step(&page_sys_kit, WORK_RUN_WANTED, &wanted, sizeof wanted);
}

static bool page_sys_sit_down(void) {
    guest_console_probed held = {.probe_time_us = page_sys_kit.time_us + 1, .status = GUEST_CONSOLE_PROBE_HELD};
    return desk_sys_kit_step(&page_sys_kit, GUEST_CONSOLE_PROBED, &held, sizeof held);
}

static bool page_sys_clear(uint16_t site_id) {
    work_site_cleared cleared = {.cleared_time_us = page_sys_kit.time_us, .person_id = PAGE_SYS_PERSON};
    site_rest_site_key(site_id, cleared.site_key);
    return desk_sys_kit_step(&page_sys_kit, WORK_SITE_CLEARED, &cleared, sizeof cleared);
}

static bool page_sys_answer(uint8_t outcome) {
    pageread_done done = {.request_num = desk_sys_kit_page_run(&page_sys_kit)->open_num, .outcome = outcome};
    return desk_sys_kit_step(&page_sys_kit, WORK_PAGE_ANSWERED, &done, sizeof done);
}

static bool page_sys_released(void) {
    const page_run_state *state = desk_sys_kit_page_run(&page_sys_kit);
    work_page_released released = {.request_num = state->open_num, .run_id = state->run_id};
    return desk_sys_kit_step(&page_sys_kit, WORK_PAGE_RELEASED, &released, sizeof released);
}

static bool page_sys_written(void) {
    const page_run_state *state = desk_sys_kit_page_run(&page_sys_kit);
    work_page_link_written written = {.request_num = state->open_num, .run_id = state->run_id, .answer = WORK_PAGE_LINK_GOOD};
    return desk_sys_kit_step(&page_sys_kit, WORK_PAGE_LINK_WRITTEN, &written, sizeof written);
}

static bool page_sys_link_seen(void) {
    pageread_done done = {.request_num = desk_sys_kit_page_run(&page_sys_kit)->open_num, .outcome = PAGEREAD_YES,
                          .box_left = 100, .box_top = 200, .box_width = 240, .box_height = 40, .point_x = 220u, .point_y = 220u};
    return desk_sys_kit_step(&page_sys_kit, WORK_PAGE_ANSWERED, &done, sizeof done);
}

static bool page_sys_next(void) {
    switch (desk_sys_kit_page_run(&page_sys_kit)->page_state) {
    case WORK_PAGE_STATE_RELEASE_FIRST:
        return page_sys_released();
    case WORK_PAGE_STATE_LINK:
        return page_sys_written();
    case WORK_PAGE_STATE_START_PAGE:
    case WORK_PAGE_STATE_START_CLICK:
        return desk_sys_kit_drain_input(&page_sys_kit);
    case WORK_PAGE_STATE_START_FIND:
    case WORK_PAGE_STATE_START_LOOK:
    case WORK_PAGE_STATE_START_LOOK_AGAIN:
        return page_sys_link_seen();
    default:
        return desk_sys_kit_clock_tick(&page_sys_kit, 0u);
    }
}

static bool page_sys_through(void) {
    const page_run_state *state = desk_sys_kit_page_run(&page_sys_kit);
    for (uint32_t step = 0; step < PAGE_SYS_OPENING && state->active != 0u && state->page_state != WORK_PAGE_STATE_LOADING; step++) {
        if (!page_sys_next()) return false;
    }
    return state->active != 0u && state->page_state == WORK_PAGE_STATE_LOADING;
}

static uint32_t page_sys_active(void) {
    return desk_sys_kit_page_run(&page_sys_kit)->active;
}

static uint32_t pictures_active(void) {
    return desk_sys_kit_run(&page_sys_kit)->active;
}

static bool page_sys_refused(uint16_t site_id, uint8_t hash_seed) {
    uint32_t before = page_sys_kit.counts.rejected_count + page_sys_kit.counts.site_refused_count;
    uint32_t pages = page_sys_active();
    uint32_t pictures = pictures_active();
    return page_sys_want(site_id, hash_seed) && page_sys_active() == pages &&
           pictures_active() == pictures && page_sys_kit.counts.rejected_count + page_sys_kit.counts.site_refused_count == before + 1u;
}

static void t_a_good_page_ends_the_run_once(ctest_t *test) {
    CHECK(test, page_sys_open());
    CHECK(test, page_sys_want(PAGE_SYS_SITE_ONE, PAGE_SYS_PLAN));
    CHECK_EQ_U64(test, page_sys_active(), 1);
    CHECK_EQ_U64(test, pictures_active(), 0);
    CHECK(test, page_sys_through());
    CHECK(test, page_sys_answer(PAGEREAD_YES));
    CHECK(test, desk_sys_kit_clock_tick(&page_sys_kit, 0u) && desk_sys_kit_clock_tick(&page_sys_kit, 0u));
    CHECK(test, page_sys_answer(PAGEREAD_YES));
    CHECK_EQ_U64(test, page_sys_active(), 0);
    CHECK_EQ_U64(test, page_sys_kit.counts.run_ended_count, 1);
    CHECK_EQ_U64(test, page_sys_kit.run_ends[0].result, WORK_RESULT_DONE);
    CHECK_EQ_U64(test, page_sys_kit.counts.person_needed_count, 0);
    CHECK_EQ_U64(test, page_sys_kit.counts.rejected_count, 0);
    CHECK(test, page_sys_want(PAGE_SYS_SITE_ONE, PAGE_SYS_PICTURES));
    CHECK_EQ_U64(test, pictures_active(), 1);
}

static void t_the_opening_is_one_chord_and_one_click(ctest_t *test) {
    static const uint16_t keys[4] = {GUEST_KEY_ALT, GUEST_KEY_HOME, GUEST_KEY_HOME, GUEST_KEY_ALT};
    static const uint8_t pressed[4] = {1u, 1u, 0u, 0u};
    CHECK(test, page_sys_open());
    CHECK(test, page_sys_want(PAGE_SYS_SITE_ONE, PAGE_SYS_PLAN));
    CHECK_EQ_U64(test, page_sys_kit.drv_trace_count, 0);
    CHECK(test, page_sys_through());
    CHECK_EQ_U64(test, page_sys_kit.counts.driver_keys, 4);
    CHECK_EQ_U64(test, page_sys_kit.counts.driver_buttons, 2);
    for (uint32_t idx = 0; idx < 4u; idx++) {
        CHECK_EQ_U64(test, page_sys_kit.drv_trace[idx].key_code, keys[idx]);
        CHECK_EQ_U64(test, page_sys_kit.drv_trace[idx].pressed, pressed[idx]);
    }
    CHECK(test, page_sys_answer(PAGEREAD_YES));
    CHECK(test, desk_sys_kit_clock_tick(&page_sys_kit, 0u) && desk_sys_kit_clock_tick(&page_sys_kit, 0u));
    CHECK(test, page_sys_answer(PAGEREAD_YES));
    CHECK_EQ_U64(test, page_sys_kit.counts.driver_keys, 4);
    CHECK_EQ_U64(test, page_sys_kit.counts.driver_buttons, 2);
}

static bool page_sys_goes_on_after_a_clear_only(void) {
    return page_sys_refused(PAGE_SYS_SITE_TWO, PAGE_SYS_PICTURES) && page_sys_released() &&
           page_sys_refused(PAGE_SYS_SITE_TWO, PAGE_SYS_PICTURES) && page_sys_refused(PAGE_SYS_SITE_TWO, PAGE_SYS_PLAN) &&
           page_sys_clear(PAGE_SYS_SITE_ONE) && page_sys_want(PAGE_SYS_SITE_TWO, PAGE_SYS_PICTURES);
}

static void t_pictures_are_refused_while_a_page_run_goes_on(ctest_t *test) {
    CHECK(test, page_sys_open());
    CHECK(test, page_sys_want(PAGE_SYS_SITE_ONE, PAGE_SYS_PLAN));
    CHECK(test, page_sys_refused(PAGE_SYS_SITE_TWO, PAGE_SYS_PICTURES));
    CHECK(test, page_sys_through());
    CHECK(test, page_sys_answer(PAGEREAD_CHALLENGE));
    CHECK_EQ_U64(test, page_sys_active(), 0);
    CHECK_EQ_U64(test, page_sys_kit.counts.person_needed_count, 1);
    CHECK(test, page_sys_goes_on_after_a_clear_only());
    CHECK_EQ_U64(test, pictures_active(), 1);
}

static void t_a_page_is_refused_while_a_picture_run_goes_on(ctest_t *test) {
    CHECK(test, page_sys_open());
    CHECK(test, page_sys_want(PAGE_SYS_SITE_ONE, PAGE_SYS_PICTURES));
    CHECK_EQ_U64(test, pictures_active(), 1);
    CHECK(test, page_sys_refused(PAGE_SYS_SITE_TWO, PAGE_SYS_PLAN));
    CHECK(test, desk_sys_kit_vm_event(&page_sys_kit, 1u, GUEST_VM_STOP));
    CHECK_EQ_U64(test, pictures_active(), 0);
    CHECK_EQ_U64(test, page_sys_kit.counts.person_needed_count, 1);
    CHECK(test, page_sys_refused(PAGE_SYS_SITE_TWO, PAGE_SYS_PLAN));
    CHECK(test, page_sys_clear(PAGE_SYS_SITE_ONE));
    CHECK(test, page_sys_want(PAGE_SYS_SITE_TWO, PAGE_SYS_PLAN));
    CHECK_EQ_U64(test, page_sys_kit.counts.rejected_count + page_sys_kit.counts.site_refused_count, 2);
}

static void t_a_restart_in_a_page_run_keeps_pictures_out(ctest_t *test) {
    CHECK(test, page_sys_open());
    CHECK(test, page_sys_want(PAGE_SYS_SITE_ONE, PAGE_SYS_PLAN));
    CHECK(test, desk_sys_kit_restart(&page_sys_kit, 2u));
    CHECK_EQ_U64(test, page_sys_active(), 0);
    CHECK_EQ_U64(test, page_sys_kit.counts.run_ended_count, 1);
    CHECK_EQ_U64(test, page_sys_kit.counts.person_needed_count, 1);
    CHECK(test, page_sys_refused(PAGE_SYS_SITE_TWO, PAGE_SYS_PICTURES));
    CHECK(test, page_sys_refused(PAGE_SYS_SITE_TWO, PAGE_SYS_PLAN));
    CHECK(test, desk_sys_kit_restart(&page_sys_kit, 3u));
    CHECK_EQ_U64(test, page_sys_kit.counts.run_ended_count, 1);
    CHECK(test, page_sys_goes_on_after_a_clear_only());
    CHECK_EQ_U64(test, page_sys_kit.counts.rejected_count, 5);
}

static void t_a_restart_in_a_picture_run_keeps_pages_out(ctest_t *test) {
    CHECK(test, page_sys_open());
    CHECK(test, page_sys_want(PAGE_SYS_SITE_ONE, PAGE_SYS_PICTURES));
    CHECK(test, desk_sys_kit_restart(&page_sys_kit, 2u));
    CHECK(test, page_sys_refused(PAGE_SYS_SITE_TWO, PAGE_SYS_PLAN));
    CHECK_EQ_U64(test, page_sys_active(), 0);
}

static void t_a_person_at_the_desk_ends_a_page_run_once(ctest_t *test) {
    CHECK(test, page_sys_open());
    CHECK(test, page_sys_want(PAGE_SYS_SITE_ONE, PAGE_SYS_PLAN));
    CHECK(test, page_sys_sit_down());
    CHECK_EQ_U64(test, page_sys_active(), 0);
    CHECK_EQ_U64(test, page_sys_kit.counts.run_ended_count, 1);
    CHECK(test, page_sys_sit_down());
    CHECK_EQ_U64(test, page_sys_kit.counts.run_ended_count, 1);
    CHECK_EQ_U64(test, page_sys_kit.run_ends[0].result, WORK_RESULT_STOPPED);
    CHECK_EQ_U64(test, page_sys_kit.run_ends[0].stop_reason, WORK_STOP_PERSON_AT_CONSOLE);
}

static void t_a_changed_description_ends_a_page_run(ctest_t *test) {
    CHECK(test, page_sys_open());
    CHECK(test, page_sys_want(PAGE_SYS_SITE_ONE, PAGE_SYS_PLAN));
    CHECK(test, page_sys_load_page(PAGE_SYS_SITE_HASH));
    CHECK_EQ_U64(test, page_sys_active(), 1);
    CHECK(test, page_sys_load_page(PAGE_SYS_SITE_HASH + 1));
    CHECK_EQ_U64(test, page_sys_active(), 0);
    CHECK_EQ_U64(test, page_sys_kit.counts.run_ended_count, 1);
    CHECK_EQ_U64(test, page_sys_kit.counts.person_needed_count, 1);
}

CTEST_SUITE("desk_page_run",
            {"a_good_page_ends_the_run_once", t_a_good_page_ends_the_run_once},
            {"the_opening_is_one_chord_and_one_click", t_the_opening_is_one_chord_and_one_click},
            {"pictures_are_refused_while_a_page_run_goes_on", t_pictures_are_refused_while_a_page_run_goes_on},
            {"a_page_is_refused_while_a_picture_run_goes_on", t_a_page_is_refused_while_a_picture_run_goes_on},
            {"a_restart_in_a_page_run_keeps_pictures_out", t_a_restart_in_a_page_run_keeps_pictures_out},
            {"a_restart_in_a_picture_run_keeps_pages_out", t_a_restart_in_a_picture_run_keeps_pages_out},
            {"a_person_at_the_desk_ends_a_page_run_once", t_a_person_at_the_desk_ends_a_page_run_once},
            {"a_changed_description_ends_a_page_run", t_a_changed_description_ends_a_page_run})
