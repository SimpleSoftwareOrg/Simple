#include <stdbool.h>
#include <stdint.h>
#include <string.h>

#include "apps/club/app/club_app.h"
#include "apps/club/clubd/tests/kit.h"
#include "ctest/ctest.h"
#include "lib/mod/declare/declare.h"

enum { STEP_MS = 100, READY_STEPS = 600, AFTER_MS = 200000 };

enum { SLOW_ROWS = 8, SLOW_HANDLERS = 8, ROW_SLOT = EV_SCOPE_SLOT * EV_SCOPE_KINDS };

static const char LIST_ARGUMENTS[] = "\"action\":\"list\"";

typedef struct few_rows {
    ev_out *out;
    uint32_t rows;
} few_rows;

static ev_handler slow_handlers[SLOW_HANDLERS];
static ev_module slow_module;
static ev_instance slow_instances[EV_MAX_INSTANCES];
static ev_subsystem slow_parts[EV_MAX_SUBSYSTEMS];
static ev_system slow_front;
static const ev_system *slow_systems[EV_MAX_SYSTEMS];
static ev_application slow_application;
static evhost_config slow_host;
static root_config slow_root;

static uint32_t lines_that_are(const char *text) {
    uint32_t found = 0;
    for (uint32_t index = 0; index < hostsim_line_count(&clubd_kit_sim); index++) {
        if (strcmp(hostsim_line_at(&clubd_kit_sim, index)->text, text) == 0) found++;
    }
    return found;
}

static bool run_to_ready(void) {
    for (uint32_t step = 0; step < READY_STEPS && lines_that_are("ready") == 0; step++) {
        if (hostsim_run_for(&clubd_kit_sim, STEP_MS) != HOSTSIM_RUNNING) return false;
    }
    return lines_that_are("ready") != 0;
}

static uint32_t call_now(void) {
    uint32_t client = clubd_kit_tool(hostsim_now(&clubd_kit_sim), "people", LIST_ARGUMENTS);
    return clubd_kit_quiet() ? client : 0;
}

static bool started(void) {
    return kit_ready(NULL) && hostsim_serve_keys(&clubd_kit_sim) == 1 && hostsim_start(&clubd_kit_sim) == HOSTSIM_RUNNING;
}

static unsigned char *few_reserve(ev_out *out, uint16_t kind, uint32_t length) {
    few_rows *few = out->host;
    if (kind == ROW_SLOT && few->rows++ >= SLOW_ROWS) return NULL;
    return ev_reserve(few->out, kind, length);
}

static void few_commit(ev_out *out) {
    const few_rows *few = out->host;
    ev_commit(few->out);
}

static void *few_scratch(ev_out *out, uint32_t *bytes) {
    const few_rows *few = out->host;
    return ev_scratch(few->out, bytes);
}

static const ev_out_ops few_out_ops = {.reserve = few_reserve, .commit = few_commit, .scratch = few_scratch};

static void slow_tick(const ev_view *view, const ev_head *head, const unsigned char *payload, ev_out *out) {
    few_rows few = {.out = out, .rows = 0};
    ev_out narrow = {.ops = &few_out_ops, .host = &few};
    declare_module.handlers[0].handle(view, head, payload, &narrow);
}

static void slow_started(const ev_view *view, const ev_head *head, const unsigned char *payload, ev_out *out) {
    few_rows few = {.out = out, .rows = 0};
    ev_out narrow = {.ops = &few_out_ops, .host = &few};
    declare_module.handlers[1].handle(view, head, payload, &narrow);
}

static bool module_slowed(void) {
    if (declare_module.handler_count > SLOW_HANDLERS) return false;
    memcpy(slow_handlers, declare_module.handlers, declare_module.handler_count * sizeof slow_handlers[0]);
    slow_handlers[0].handle = slow_tick;
    slow_handlers[1].handle = slow_started;
    slow_module = declare_module;
    slow_module.handlers = slow_handlers;
    return true;
}

static bool front_slowed(const ev_system *front) {
    const ev_subsystem *serving = &front->subsystems[0];
    if (front->subsystem_count > EV_MAX_SUBSYSTEMS || serving->instance_count > EV_MAX_INSTANCES) return false;
    memcpy(slow_parts, front->subsystems, front->subsystem_count * sizeof slow_parts[0]);
    memcpy(slow_instances, serving->instances, serving->instance_count * sizeof slow_instances[0]);
    slow_parts[0].instances = slow_instances;
    slow_front = *front;
    slow_front.subsystems = slow_parts;
    for (uint16_t index = 0; index < serving->instance_count; index++) {
        if (slow_instances[index].module != &declare_module) continue;
        slow_instances[index].module = &slow_module;
        return module_slowed();
    }
    return false;
}

static bool started_with_few_rows_a_step(void) {
    hostsim_config given = {.root = &slow_root};
    const ev_application *club = clubd_root_config.host->application;
    if (club->system_count > EV_MAX_SYSTEMS || !front_slowed(club->systems[CLUB_FRONT])) return false;
    memcpy(slow_systems, club->systems, club->system_count * sizeof slow_systems[0]);
    slow_systems[CLUB_FRONT] = &slow_front;
    slow_application = *club;
    slow_application.systems = slow_systems;
    slow_host = *clubd_root_config.host;
    slow_host.application = &slow_application;
    slow_root = clubd_root_config;
    slow_root.host = &slow_host;
    return club_disk_ready(&given) && hostsim_init(&clubd_kit_sim, &given) && hostsim_serve_keys(&clubd_kit_sim) == 1 &&
           hostsim_start(&clubd_kit_sim) == HOSTSIM_RUNNING;
}

static uint32_t call_at_once(void) {
    uint32_t client = clubd_kit_tool(hostsim_now(&clubd_kit_sim), "people", LIST_ARGUMENTS);
    return hostsim_run_for(&clubd_kit_sim, STEP_MS) == HOSTSIM_RUNNING ? client : 0;
}

static void t_a_new_state_is_ready_in_its_start(ctest_t *test) {
    CHECK(test, started());
    CHECK_EQ_U64(test, kit_said("serving http://"), 1);
    CHECK_EQ_U64(test, lines_that_are("ready"), 1);
    CHECK_EQ_U64(test, clubd_kit_status_of(call_now()), 200);
    CHECK(test, clubd_kit_stopped());
}

static void t_a_table_of_many_steps_says_ready_once_it_is_declared(ctest_t *test) {
    CHECK(test, started_with_few_rows_a_step());
    CHECK_EQ_U64(test, kit_said("serving http://"), 1);
    CHECK_EQ_U64(test, lines_that_are("ready"), 0);
    CHECK_EQ_U64(test, clubd_kit_status_of(call_at_once()), 503);
    CHECK(test, run_to_ready());
    CHECK_EQ_U64(test, clubd_kit_status_of(call_now()), 200);
    CHECK_EQ_I64(test, hostsim_run_for(&clubd_kit_sim, AFTER_MS), HOSTSIM_RUNNING);
    CHECK_EQ_U64(test, lines_that_are("ready"), 1);
    CHECK_EQ_U64(test, kit_said("not ready"), 0);
    CHECK(test, clubd_kit_stopped());
}

static void t_a_declared_state_is_ready_right_after_serving(ctest_t *test) {
    CHECK(test, clubd_kit_serving());
    CHECK(test, run_to_ready());
    CHECK(test, clubd_kit_stopped());
    CHECK_EQ_I64(test, hostsim_start(&clubd_kit_sim), HOSTSIM_RUNNING);
    CHECK_EQ_U64(test, lines_that_are("ready"), 2);
    CHECK_EQ_U64(test, clubd_kit_status_of(call_now()), 200);
    CHECK(test, clubd_kit_stopped());
}

CTEST_SUITE("clubd_ready",
            {"a_new_state_is_ready_in_its_start", t_a_new_state_is_ready_in_its_start},
            {"a_table_of_many_steps_says_ready_once_it_is_declared", t_a_table_of_many_steps_says_ready_once_it_is_declared},
            {"a_declared_state_is_ready_right_after_serving", t_a_declared_state_is_ready_right_after_serving})
