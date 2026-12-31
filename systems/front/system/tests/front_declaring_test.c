#include <string.h>

#include "ctest/ctest.h"
#include "lib/mod/declare/declare.h"
#include "systems/front/system/front_table.h"
#include "systems/front/system/tests/front_rig.h"
#include "systems/front/system/tests/golden_rows.h"

enum { ANSWER_ROOM = 70000, EARLY_CONN = 31, LATER_CONN = 32, SUBSYSTEMS_MAX = 4, VARIANT_ENDPOINTS = 2 };

enum { ROW_SLOT = EV_SCOPE_SLOT * EV_SCOPE_KINDS, ROWS_BEFORE = 8, HANDLERS = 3, EMITS = 2, GROUPS_MAX = 60 };

static const char declaring[] = "HTTP/1.1 503 Service Unavailable\r\nRetry-After: 1\r\n";
static const char served[] = "HTTP/1.1 200";
static char answer[ANSWER_ROOM];
static declare_action variant_actions[FRONT_ACTIONS];
static declare_endpoint variant_endpoints[VARIANT_ENDPOINTS];

typedef struct front_variant {
    ev_instance instances[FRONT_INSTANCES];
    ev_subsystem subsystems[SUBSYSTEMS_MAX];
    ev_system front;
    const ev_system *systems[RIG_SYSTEMS];
    ev_application application;
    declare_state declared;
} front_variant;

static front_variant next_variant;
static front_variant before_variant;

typedef struct eight_rows {
    ev_out *out;
    uint32_t rows;
} eight_rows;

static unsigned char *eight_reserve(ev_out *out, uint16_t kind, uint32_t length) {
    eight_rows *eight = out->host;
    if (kind == ROW_SLOT && eight->rows++ >= ROWS_BEFORE) return NULL;
    return ev_reserve(eight->out, kind, length);
}

static void eight_commit(ev_out *out) {
    const eight_rows *eight = out->host;
    ev_commit(eight->out);
}

static void *eight_scratch(ev_out *out, uint32_t *bytes) {
    const eight_rows *eight = out->host;
    return ev_scratch(eight->out, bytes);
}

static const ev_out_ops eight_out_ops = {.reserve = eight_reserve, .commit = eight_commit, .scratch = eight_scratch};

static void before_tick(const ev_view *view, const ev_head *head, const unsigned char *payload, ev_out *out) {
    eight_rows eight = {.out = out, .rows = 0};
    ev_out narrow = {.ops = &eight_out_ops, .host = &eight};
    declare_module.handlers[0].handle(view, head, payload, &narrow);
}

static void before_started(const ev_view *view, const ev_head *head, const unsigned char *payload, ev_out *out) {
    eight_rows eight = {.out = out, .rows = 0};
    ev_out narrow = {.ops = &eight_out_ops, .host = &eight};
    declare_module.handlers[1].handle(view, head, payload, &narrow);
}

static ev_handler before_handlers[HANDLERS];
static ev_emit before_emits[EMITS];
static ev_module before_module;

static const ev_module *module_before(void) {
    memcpy(before_handlers, declare_module.handlers, sizeof before_handlers);
    memcpy(before_emits, declare_module.handlers[0].emits, sizeof before_emits);
    before_emits[0].most = ROWS_BEFORE;
    before_emits[0].bytes = 0;
    before_handlers[0].handle = before_tick;
    before_handlers[1].handle = before_started;
    before_handlers[0].emits = before_emits;
    before_handlers[1].emits = before_emits;
    before_module = declare_module;
    before_module.handlers = before_handlers;
    return &before_module;
}

static bool answered_with(uint64_t conn, const char *start) {
    uint32_t length = rig_answer_of(conn, answer, sizeof answer);
    return length >= strlen(start) && memcmp(answer, start, strlen(start)) == 0;
}

static bool call_answers(uint64_t conn, const char *start) {
    if (rig_push_call(conn, rig_call_body) != EVHOST_OK || rig_run_idle() != EVHOST_OK) return false;
    return answered_with(conn, start);
}

static uint32_t declare_index(const ev_subsystem *subsystem) {
    for (uint32_t index = 0; index < subsystem->instance_count && index < FRONT_INSTANCES; index++) {
        if (strcmp(subsystem->instances[index].module->name, "declare.rows") == 0) return index;
    }
    return FRONT_INSTANCES;
}

static const ev_application *variant_in(front_variant *variant, void (*change)(declare_table *table), const ev_module *module) {
    const ev_system *front = rig_front();
    uint32_t index = declare_index(&front->subsystems[0]);
    if (index >= FRONT_INSTANCES || front->subsystem_count > SUBSYSTEMS_MAX) return NULL;
    memcpy(variant->instances, front->subsystems[0].instances, sizeof variant->instances);
    memcpy(variant->subsystems, front->subsystems, front->subsystem_count * sizeof(ev_subsystem));
    memcpy(&variant->declared, variant->instances[index].initial, sizeof variant->declared);
    if (change != NULL) change(&variant->declared.table);
    variant->instances[index].initial = &variant->declared;
    variant->instances[index].module = module;
    variant->subsystems[0].instances = variant->instances;
    variant->front = *front;
    variant->front.subsystems = variant->subsystems;
    memcpy(variant->systems, rig_app()->systems, sizeof variant->systems);
    variant->systems[RIG_FRONT] = &variant->front;
    variant->application = *rig_app();
    variant->application.systems = variant->systems;
    return &variant->application;
}

static const ev_application *variant_of(void (*change)(declare_table *table)) {
    return variant_in(&next_variant, change, &declare_module);
}

static const ev_application *variant_before(void (*change)(declare_table *table)) {
    return variant_in(&before_variant, change, module_before());
}

static void change_every_action_summary(declare_table *table) {
    memcpy(variant_actions, table->actions, sizeof variant_actions);
    for (uint32_t index = 0; index < FRONT_ACTIONS; index++) {
        variant_actions[index].summary = "A summary the next version words differently.";
    }
    table->actions = variant_actions;
}

static void add_a_malformed_endpoint(declare_table *table) {
    memset(variant_endpoints, 0, sizeof variant_endpoints);
    memcpy(variant_endpoints, table->endpoints, sizeof(declare_endpoint));
    variant_endpoints[1] = (declare_endpoint){.path = "/second", .verbs = 1, .serve = 2, .order = 1};
    table->endpoints = variant_endpoints;
    table->endpoint_count = VARIANT_ENDPOINTS;
}

static uint32_t rows_sent_in_this_start(void) {
    const declare_progress *progress = rig_state(RIG_FRONT, "declare.progress");
    uint32_t sent = 0;
    for (uint32_t place = 0; progress != NULL && place < DECLARE_PLACES; place++) sent += progress->rows[place].current;
    return sent;
}

static void t_a_new_log_is_complete_after_its_start(ctest_t *test) {
    CHECK(test, rig_open_as(rig_app(), false));
    CHECK(test, rig_declared());
    CHECK(test, call_answers(LATER_CONN, served));
    rig_close();
}

static void t_a_restart_on_a_full_log_is_complete_when_the_rows_are_back(ctest_t *test) {
    CHECK(test, rig_open());
    CHECK(test, rig_reopen(rig_app()));
    CHECK(test, rig_declared());
    CHECK(test, call_answers(LATER_CONN, served));
    rig_close();
}

static void t_an_upgrade_with_changed_rows_is_complete_after_its_start(ctest_t *test) {
    const ev_application *upgraded = variant_of(change_every_action_summary);
    CHECK(test, upgraded != NULL);
    CHECK(test, rig_open());
    CHECK(test, rig_reopen(upgraded));
    CHECK(test, rig_declared());
    CHECK_EQ_U64(test, rows_sent_in_this_start(), FRONT_LEGACY_ACTIONS);
    CHECK(test, call_answers(LATER_CONN, served));
    rig_close();
}

static void killed_after(ctest_t *test, uint32_t groups, bool *idle) {
    const ev_application *upgraded = variant_of(change_every_action_summary);
    CHECK(test, rig_open());
    CHECK(test, rig_reopen_for(upgraded, groups, idle));
    CHECK(test, rig_reopen(upgraded));
    CHECK(test, rig_declared());
    CHECK_EQ_U64(test, rows_sent_in_this_start(), 0);
    CHECK(test, call_answers(LATER_CONN, served));
    rig_close();
}

static void t_a_kill_after_any_group_goes_on_where_it_stood(ctest_t *test) {
    uint32_t groups = 0;
    bool idle = false;
    while (!idle && groups < GROUPS_MAX) killed_after(test, groups++, &idle);
    CHECK(test, idle && groups > 2u);
}

static void t_the_program_before_goes_on_from_a_log_of_this_one(ctest_t *test) {
    const ev_application *before = variant_before(change_every_action_summary);
    uint32_t ticks = 0;
    CHECK(test, before != NULL);
    CHECK(test, rig_open());
    CHECK(test, rig_reopen(before));
    CHECK(test, !rig_declared());
    CHECK(test, call_answers(EARLY_CONN, declaring));
    CHECK(test, rig_rest_until_declared(&ticks) && ticks > 0u);
    CHECK(test, call_answers(LATER_CONN, served));
    rig_close();
}

static void t_the_program_before_has_nothing_to_send_after_a_start_of_this_one(ctest_t *test) {
    bool idle = false;
    CHECK(test, rig_open());
    CHECK(test, rig_reopen_for(variant_of(change_every_action_summary), 1, &idle));
    CHECK(test, rig_reopen(variant_before(change_every_action_summary)));
    CHECK(test, rig_declared());
    CHECK_EQ_U64(test, rows_sent_in_this_start(), 0);
    CHECK(test, call_answers(LATER_CONN, served));
    rig_close();
}

static void t_this_program_ends_what_the_one_before_began(ctest_t *test) {
    CHECK(test, rig_open_as(variant_before(NULL), false));
    CHECK(test, !rig_declared());
    CHECK_EQ_U64(test, rows_sent_in_this_start(), ROWS_BEFORE);
    CHECK(test, rig_reopen(rig_app()));
    CHECK(test, rig_declared());
    CHECK(test, call_answers(LATER_CONN, served));
    rig_close();
}

static void t_a_refused_row_keeps_503(ctest_t *test) {
    const ev_application *refusing = variant_of(add_a_malformed_endpoint);
    uint32_t ticks = 0;
    CHECK(test, refusing != NULL);
    CHECK(test, rig_open_as(refusing, false));
    CHECK(test, !rig_rest_until_declared(&ticks));
    CHECK(test, call_answers(EARLY_CONN, declaring));
    CHECK_EQ_U64(test, rig_open_calls(), 0);
    rig_close();
}

CTEST_SUITE("front_declaring", {"a_new_log_is_complete_after_its_start", t_a_new_log_is_complete_after_its_start},
            {"a_restart_on_a_full_log_is_complete_when_the_rows_are_back",
             t_a_restart_on_a_full_log_is_complete_when_the_rows_are_back},
            {"an_upgrade_with_changed_rows_is_complete_after_its_start",
             t_an_upgrade_with_changed_rows_is_complete_after_its_start},
            {"a_kill_after_any_group_goes_on_where_it_stood", t_a_kill_after_any_group_goes_on_where_it_stood},
            {"the_program_before_goes_on_from_a_log_of_this_one", t_the_program_before_goes_on_from_a_log_of_this_one},
            {"the_program_before_has_nothing_to_send_after_a_start_of_this_one",
             t_the_program_before_has_nothing_to_send_after_a_start_of_this_one},
            {"this_program_ends_what_the_one_before_began", t_this_program_ends_what_the_one_before_began},
            {"a_refused_row_keeps_503", t_a_refused_row_keeps_503})
