#include <string.h>

#include "ctest/ctest.h"
#include "lib/mod/clock/catalog/clock_catalog.h"
#include "lib/mod/http/catalog/http_catalog.h"
#include "lib/mod/io/catalog/io_catalog.h"
#include "lib/mod/outcall/outcall.h"
#include "lib/mod/mcpserve/mcpserve.h"
#include "systems/front/mcp/catalog/mcp_catalog.h"
#include "systems/front/foreign/front_foreign.h"
#include "systems/front/notify/alerts/alerts.h"
#include "systems/front/notify/catalog/notify_catalog.h"
#include "systems/front/notify/notify_ask/notify_ask.h"
#include "systems/front/notify/notify_view/notify_view.h"
#include "systems/front/shared/watchbook/watchbook.h"
#include "systems/front/shared/front_people/front_people.h"
#include "systems/front/system/front_press.h"
#include "systems/front/system/front_system.h"

enum { FRONT_QUEUE_PLACE = 8, FRONT_PRESS_PLACE = 9 };

static const char *const instance_names[FRONT_INSTANCES] = {
    "http.route",       "mcpserve.serve", "mcpserve.reply", "caller.directory", "endpoints.table",
    "declare.rows",     "signin.check",   "signin.fetch",   "outcall.queue",
    "press.book"};

static const ev_subsystem *front_mcp(void) {
    return &front_system.subsystems[0];
}

static void t_the_system_is_front_with_mcp_and_notify(ctest_t *test) {
    CHECK_EQ_STR(test, front_system.name, "front");
    CHECK_EQ_U64(test, front_system.subsystem_count, 2);
    CHECK_EQ_STR(test, front_mcp()->name, "mcp");
    CHECK(test, front_mcp()->catalog == &mcp_catalog);
    CHECK_EQ_STR(test, front_system.subsystems[1].name, "notify");
    CHECK(test, front_system.subsystems[1].catalog == &notify_catalog);
    CHECK_EQ_U64(test, front_system.subsystems[1].instance_count, FRONT_NOTIFY_INSTANCES);
    CHECK_EQ_U64(test, front_system.shared_count, FRONT_SHARED_INSTANCES);
    CHECK(test, front_system.foreign == &front_foreign);
}

static void t_the_notify_instances_are_alerts_ask_view_and_watchbook(ctest_t *test) {
    const ev_subsystem *notify = &front_system.subsystems[1];
    CHECK_EQ_U64(test, notify->instance_count, 4);
    CHECK(test, notify->instances[0].module == &alerts_module);
    CHECK(test, notify->instances[1].module == &notify_ask_module);
    CHECK(test, notify->instances[2].module == &notify_view_module);
    CHECK(test, notify->instances[3].module == &watchbook_module);
    for (uint16_t index = 0; index < 4; index++) {
        CHECK_EQ_U64(test, notify->instances[index].state_bytes, notify->instances[index].module->state_bytes);
        CHECK_EQ_U64(test, notify->instances[index].state != NULL, notify->instances[index].state_bytes > 0u);
        CHECK_EQ_U64(test, notify->instances[index].bind_count, 0);
    }
}

static void t_the_shared_instance_is_front_people(ctest_t *test) {
    CHECK(test, front_system.shared[0].module == &front_people_module);
    CHECK_EQ_U64(test, front_system.shared[0].state_bytes, front_people_module.state_bytes);
    CHECK(test, front_system.shared[0].state != NULL);
}

static void t_the_nine_instances_of_d9_come_first_and_the_press_last(ctest_t *test) {
    CHECK_EQ_U64(test, front_mcp()->instance_count, FRONT_INSTANCES);
    for (uint16_t index = 0; index < FRONT_INSTANCES; index++) {
        CHECK_EQ_STR(test, front_mcp()->instances[index].module->name, instance_names[index]);
    }
}

static void t_each_state_object_is_as_big_as_its_module_says(ctest_t *test) {
    for (uint16_t index = 0; index < FRONT_INSTANCES; index++) {
        const ev_instance *instance = &front_mcp()->instances[index];
        CHECK_EQ_U64(test, instance->state_bytes, instance->module->state_bytes);
        CHECK_EQ_U64(test, instance->state != NULL, instance->state_bytes > 0u);
    }
}

static uint16_t front_binds_wanted(uint16_t index) {
    if (index == 1u) return FRONT_SERVE_BINDS + FRONT_BLOB_BINDS;
    return index == FRONT_PRESS_PLACE ? FRONT_PRESS_BINDS : 0u;
}

static void t_the_serve_slots_of_systems_1_to_4_are_bound(ctest_t *test) {
    static const uint16_t kinds[] = {MCP_CALL_REQUEST_1, MCP_CALL_REQUEST_2, MCP_CALL_REQUEST_3, MCP_CALL_REQUEST_4};
    const ev_instance *serve = &front_mcp()->instances[1];
    for (uint16_t index = 0; index < FRONT_INSTANCES; index++) {
        CHECK_EQ_U64(test, front_mcp()->instances[index].bind_count, front_binds_wanted(index));
    }
    for (uint16_t slot = 0; slot < FRONT_LEGACY_SERVE_BINDS; slot++) {
        CHECK_EQ_U64(test, serve->binds[slot].slot, MCPSERVE_ENVELOPE_SLOT_FIRST + slot);
        CHECK_EQ_U64(test, serve->binds[slot].kind, kinds[slot]);
    }
}

static void t_fragment_binds_follow_in_slot_order_within_the_served_slots(ctest_t *test) {
    const ev_instance *serve = &front_mcp()->instances[1];
    CHECK(test, FRONT_SERVE_BINDS >= FRONT_LEGACY_SERVE_BINDS);
    CHECK(test, FRONT_SERVE_BINDS <= MCPSERVE_SYSTEMS_SERVED);
    for (uint16_t index = FRONT_LEGACY_SERVE_BINDS; index < FRONT_SERVE_BINDS; index++) {
        CHECK(test, serve->binds[index].slot > serve->binds[index - 1u].slot);
        CHECK(test, serve->binds[index].slot < MCPSERVE_ENVELOPE_SLOT_FIRST + MCPSERVE_SYSTEMS_SERVED);
        CHECK(test, serve->binds[index].kind != 0);
    }
}

static void t_the_serve_send_blob_slot_is_bound_and_blobs_are_outlets(ctest_t *test) {
    const ev_instance *serve = &front_mcp()->instances[1];
    CHECK_EQ_U64(test, serve->binds[FRONT_SERVE_BINDS + 0u].slot, MCPSERVE_BLOB_PART_SLOT);
    CHECK_EQ_U64(test, serve->binds[FRONT_SERVE_BINDS + 0u].kind, MCP_IO_BLOB_PART);
    CHECK_EQ_U64(test, serve->binds[FRONT_SERVE_BINDS + 1u].slot, MCPSERVE_BLOB_CLOSE_SLOT);
    CHECK_EQ_U64(test, serve->binds[FRONT_SERVE_BINDS + 1u].kind, MCP_IO_BLOB_CLOSE);
    CHECK_EQ_U64(test, serve->binds[FRONT_SERVE_BINDS + 2u].slot, MCPSERVE_SEND_BLOB_SLOT);
    CHECK_EQ_U64(test, serve->binds[FRONT_SERVE_BINDS + 2u].kind, MCP_HTTP_SEND_BLOB);
    CHECK_EQ_U64(test, front_system.outlets[6].kind, MCP_HTTP_SEND_BLOB);
    CHECK(test, front_system.outlets[6].entry == &http_send_blob_entry);
    CHECK_EQ_U64(test, front_system.outlets[7].kind, MCP_IO_BLOB_PART);
    CHECK(test, front_system.outlets[7].entry == &io_blob_part_entry);
    CHECK_EQ_U64(test, front_system.outlets[8].kind, MCP_IO_BLOB_CLOSE);
    CHECK(test, front_system.outlets[8].entry == &io_blob_close_entry);
}

static void t_inputs_are_the_eleven_that_have_a_subscriber(ctest_t *test) {
    static const uint16_t kinds[] = {MCP_HTTP_RECEIVED, MCP_HTTP_REFUSED,     MCP_HTTP_CLOSED,   MCP_CLOCK_TICK,
                                     MCP_OUTCALL_ANSWERED, MCP_SIGNIN_ISSUER, MCP_IO_BLOB_STORED, MCP_SIGNIN_HOLD,
                                     MCP_PRESS_ASKED,      NOTIFY_WATCH_BEGAN, NOTIFY_WATCH_OVER};
    CHECK_EQ_U64(test, front_system.input_count, 11);
    for (uint16_t index = 0; index < 11; index++) CHECK_EQ_U64(test, front_system.inputs[index].kind, kinds[index]);
}

static void t_front_declares_io_blob_stored(ctest_t *test) {
    const ev_instance *queue = &front_mcp()->instances[FRONT_QUEUE_PLACE];
    const outcall_state *initial = queue->initial;
    CHECK(test, front_system.inputs[6].entry == &io_blob_stored_entry);
    CHECK_EQ_U64(test, front_system.inputs[6].kind, MCP_IO_BLOB_STORED);
    CHECK_EQ_STR(test, queue->module->name, "outcall.queue");
    CHECK(test, initial != NULL);
    CHECK_EQ_U64(test, initial->blobs.system, FRONT_SYSTEM_NUMBER);
}

static void t_outlets_are_the_five_after_ax3_and_the_clock_wake(ctest_t *test) {
    static const uint16_t kinds[] = {MCP_HTTP_SEND, MCP_HTTP_RECEIVED, MCP_IO_LINE, MCP_OUTCALL_REQUEST};
    CHECK_EQ_U64(test, front_system.outlet_count, 9);
    CHECK_EQ_U64(test, front_system.outlets[5].kind, MCP_CLOCK_WAKE);
    CHECK(test, front_system.outlets[5].entry == &clock_wake_entry);
    for (uint16_t index = 0; index < 4; index++) CHECK_EQ_U64(test, front_system.outlets[index].kind, kinds[index]);
}

static void t_outlets_include_http_refused(ctest_t *test) {
    CHECK_EQ_U64(test, front_system.outlets[4].kind, MCP_HTTP_REFUSED);
    CHECK(test, front_system.outlets[4].entry == &http_refused_entry);
}

static void t_budgets_are_those_of_7_3(ctest_t *test) {
    CHECK_EQ_U64(test, front_system.inbox_inputs, 4);
    CHECK_EQ_U64(test, front_system.inbox_bytes, 131072);
    CHECK_EQ_U64(test, front_system.step_bytes, 4194304);
}

CTEST_SUITE("front_instances",
            {"the_system_is_front_with_mcp_and_notify", t_the_system_is_front_with_mcp_and_notify},
            {"the_nine_instances_of_d9_come_first_and_the_press_last", t_the_nine_instances_of_d9_come_first_and_the_press_last},
            {"each_state_object_is_as_big_as_its_module_says", t_each_state_object_is_as_big_as_its_module_says},
            {"the_serve_slots_of_systems_1_to_4_are_bound", t_the_serve_slots_of_systems_1_to_4_are_bound},
            {"fragment_binds_follow_in_slot_order_within_the_served_slots", t_fragment_binds_follow_in_slot_order_within_the_served_slots},
            {"the_serve_send_blob_slot_is_bound_and_blobs_are_outlets",
             t_the_serve_send_blob_slot_is_bound_and_blobs_are_outlets},
            {"the_notify_instances_are_alerts_ask_view_and_watchbook", t_the_notify_instances_are_alerts_ask_view_and_watchbook},
            {"the_shared_instance_is_front_people", t_the_shared_instance_is_front_people},
            {"inputs_are_the_eleven_that_have_a_subscriber", t_inputs_are_the_eleven_that_have_a_subscriber},
            {"front_declares_io_blob_stored", t_front_declares_io_blob_stored},
            {"outlets_are_the_five_after_ax3_and_the_clock_wake", t_outlets_are_the_five_after_ax3_and_the_clock_wake},
            {"outlets_include_http_refused", t_outlets_include_http_refused},
            {"budgets_are_those_of_7_3", t_budgets_are_those_of_7_3})
