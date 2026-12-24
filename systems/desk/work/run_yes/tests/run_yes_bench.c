#include "systems/desk/work/run_yes/tests/run_yes_bench.h"

#include <string.h>

#include "systems/desk/work/site_rest/site_rest.h"

enum { YES_AREA_BYTES = 2097152, YES_STEP_BYTES = 65536, YES_PLAN_BYTES = 96 };

const int64_t yes_now = 1704067200000000;
const int64_t yes_second = 1000000;

static _Alignas(8) unsigned char yes_area[YES_AREA_BYTES];
static _Alignas(8) unsigned char yes_journal[YES_AREA_BYTES];
run_yes_state yes_storage;
evtest_kit yes_kit;

static const ev_instance yes_instances[] = {{.module = &run_yes_module, .state = &yes_storage, .state_bytes = sizeof yes_storage}};
static const ev_subsystem yes_subsystem = {.name = "work", .catalog = &work_catalog, .instances = yes_instances, .instance_count = 1};
static const ev_kind_ref yes_inputs[] = {
    {WORK_RUN_YES_SET, &work_run_yes_set_entry}, {WORK_YES_WANTED, &work_yes_wanted_entry},
    {WORK_PAGE_PLAN_LOADED, &work_page_plan_loaded_entry}, {WORK_PAGE_RUN_STARTED, &work_page_run_started_entry},
    {WORK_RUN_ENDED, &work_run_ended_entry}};

static bool yes_send(uint16_t kind, const void *payload, uint32_t bytes, int64_t after_s) {
    const evtest_event event = {.kind = kind, .len = bytes, .payload = payload, .time_us = yes_now + after_s * yes_second, .stored = true};
    return evtest_kit_step(&yes_kit, &event) == EVTEST_OK;
}

bool yes_plan(uint8_t seed, uint8_t own_test) {
    static unsigned char room[YES_PLAN_BYTES];
    work_page_plan_loaded plan = {.step_count = 1u, .screen_count = 1u, .job = WORK_PAGE_JOB_CREATE, .own_test = own_test};
    const work_page_step step = {.wait_ms = 1000u, .kind = WORK_PAGE_STEP_OPEN};
    memset(plan.plan_hash, seed, sizeof plan.plan_hash);
    memset(plan.site_hash, seed + 1, sizeof plan.site_hash);
    memcpy(room, &plan, sizeof plan);
    memcpy(room + sizeof plan, &step, sizeof step);
    return yes_send(WORK_PAGE_PLAN_LOADED, room, sizeof room, 0);
}

work_run_yes_set yes_event(void) {
    work_run_yes_set event = {.given_time_us = yes_now, .end_time_us = yes_now + 600 * yes_second, .person_id = 4u, .given = 1u,
                              .sender = WORK_SENT_BY_HOST};
    memset(event.plan_hash, 10, sizeof event.plan_hash);
    memset(event.site_hash, 11, sizeof event.site_hash);
    memset(event.text_hash, 12, sizeof event.text_hash);
    site_rest_site_key(YES_SITE, event.site_key);
    return event;
}

bool yes_give(const work_run_yes_set *event, int64_t after_s) { return yes_send(WORK_RUN_YES_SET, event, sizeof *event, after_s); }

bool yes_run_starts(uint32_t run_id) {
    work_page_run_started event = {.run_id = run_id, .site_id = YES_SITE, .step_count = 1u};
    memset(event.plan_hash, 10, sizeof event.plan_hash);
    memset(event.site_hash, 11, sizeof event.site_hash);
    return yes_send(WORK_PAGE_RUN_STARTED, &event, sizeof event, 1);
}

bool yes_run_ends(uint32_t run_id) {
    const work_run_ended event = {.run_id = run_id, .result = WORK_RESULT_STOPPED, .next_action = WORK_NEXT_NONE};
    return yes_send(WORK_RUN_ENDED, &event, sizeof event, 2);
}

bool yes_open(uint8_t own_test) {
    const evtest_config config = {.system_name = "desk", .subsystem = &yes_subsystem, .module = "work.run_yes", .area = yes_area,
                                  .area_bytes = sizeof yes_area, .system_number = 1};
    const evtest_kit_config extra = {.journal = yes_journal, .journal_bytes = sizeof yes_journal, .step_bytes = YES_STEP_BYTES,
                                     .inputs = yes_inputs, .input_count = sizeof yes_inputs / sizeof yes_inputs[0]};
    memset(&yes_storage, 0, sizeof yes_storage);
    return evtest_kit_open(&yes_kit, &config, &extra, NULL) == EVTEST_OK && yes_plan(10u, own_test);
}

bool yes_running(const work_run_yes_set *event) {
    return yes_open(1u) && yes_give(event, 0) && yes_run_starts(YES_RUN);
}

work_yes_wanted yes_question(uint64_t number) {
    work_yes_wanted event = {.request_num = number, .run_id = YES_RUN, .site_id = YES_SITE, .before = WORK_YES_BEFORE_CHANGE};
    memset(event.plan_hash, 10, sizeof event.plan_hash);
    memset(event.site_hash, 11, sizeof event.site_hash);
    memset(event.text_hash, 12, sizeof event.text_hash);
    return event;
}

uint32_t yes_ask(const work_yes_wanted *question, int64_t after_s, work_yes_answered *answer) {
    uint32_t found = 0u;
    memset(answer, 0, sizeof *answer);
    if (!yes_send(WORK_YES_WANTED, question, sizeof *question, after_s)) return UINT32_MAX;
    for (uint32_t index = 0u; index < evtest_output_count(&yes_kit.bench); index++) {
        ev_head head;
        const unsigned char *payload = NULL;
        if (!evtest_output(&yes_kit.bench, index, &head, &payload) || head.kind != WORK_YES_ANSWERED) continue;
        memcpy(answer, payload, sizeof *answer);
        found++;
    }
    return found;
}
