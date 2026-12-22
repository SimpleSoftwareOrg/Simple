#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>
#include <string.h>

#include "ctest/ctest.h"
#include "lib/rt/evtest/evtest.h"
#include "systems/inbox/mail/catalog/mail_catalog.h"
#include "systems/inbox/mail/mail_bridge/mail_bridge.h"
#include "systems/inbox/sources/catalog/sources_catalog.h"

enum {
    MBRIDGE_TEST_INPUT_HANDLERS = 16,
    MBRIDGE_TEST_INPUT_AREA_BYTES = 4096
};

static _Alignas(8) unsigned char mbridge_test_input_area[MBRIDGE_TEST_INPUT_AREA_BYTES];
static evtest mbridge_test_input_bench;
static ev_handler mbridge_test_input_mail_handlers[MBRIDGE_TEST_INPUT_HANDLERS];
static ev_handler mbridge_test_input_source_handlers[MBRIDGE_TEST_INPUT_HANDLERS];
static ev_module mbridge_test_input_module;
static ev_instance mbridge_test_input_instance;
static ev_subsystem mbridge_test_input_subsystem;

static uint16_t mbridge_test_input_collect(ev_handler *handlers, uint16_t scope) {
    uint16_t count = 0;
    for (uint16_t index = 0; index < mail_bridge_module.handler_count; index++) {
        const ev_handler *row = &mail_bridge_module.handlers[index];
        if (row->kind / EV_SCOPE_KINDS != scope) continue;
        if (count >= MBRIDGE_TEST_INPUT_HANDLERS) return 0;
        handlers[count] = *row;
        handlers[count].emits = NULL;
        handlers[count].emit_count = 0;
        count++;
    }
    return count;
}

static bool mbridge_test_input_open(uint16_t scope) {
    ev_handler *handlers = scope == MAIL_SCOPE ? mbridge_test_input_mail_handlers
                                                : mbridge_test_input_source_handlers;
    const char *module_name = scope == MAIL_SCOPE ? "mail.bridge" : "sources.bridge";
    const char *subsystem_name = scope == MAIL_SCOPE ? "mail" : "sources";
    const ev_catalog *catalog = scope == MAIL_SCOPE ? &mail_catalog : &sources_catalog;
    uint16_t count = mbridge_test_input_collect(handlers, scope);
    if (count == 0U) return false;
    mbridge_test_input_module = (ev_module){.name = module_name, .handlers = handlers, .handler_count = count};
    mbridge_test_input_instance = (ev_instance){.module = &mbridge_test_input_module};
    mbridge_test_input_subsystem = (ev_subsystem){.name = subsystem_name, .catalog = catalog,
                                                  .instances = &mbridge_test_input_instance,
                                                  .instance_count = 1};
    evtest_config config = {.system_name = "inbox", .subsystem = &mbridge_test_input_subsystem,
                            .module = module_name, .area = mbridge_test_input_area,
                            .area_bytes = sizeof mbridge_test_input_area,
                            .system_number = MAIL_SYSTEM_NUMBER};
    evwire_report report;
    memset(mbridge_test_input_area, 0, sizeof mbridge_test_input_area);
    return evtest_open(&mbridge_test_input_bench, &config, &report) == EVTEST_OK;
}

static bool mbridge_test_input_refused(uint16_t kind, const void *payload, uint32_t len) {
    uint16_t scope = (uint16_t)(kind / EV_SCOPE_KINDS);
    if (!mbridge_test_input_open(scope)) return false;
    evtest_event event = {.kind = kind, .len = len, .payload = payload,
                          .time_us = 123456789, .stored = false};
    evtest_rc delivered = evtest_deliver(&mbridge_test_input_bench, &event);
    return delivered == EVTEST_INVALID && evtest_output_count(&mbridge_test_input_bench) == 0;
}

static void t_mail_bridge_short_length_emits_nothing(ctest_t *test) {
    static unsigned char payload[168];
    memset(payload, 0, sizeof payload);
    for (uint16_t index = 0; index < mail_bridge_module.handler_count; index++) {
        const ev_handler *handler = &mail_bridge_module.handlers[index];
        uint32_t length = handler->entry->fixed_bytes - 1U;
        CHECK(test, mbridge_test_input_refused(handler->kind, payload, length));
    }
}

static void t_mail_bridge_tail_over_limit_emits_nothing(ctest_t *test) {
    static unsigned char payload[176];
    memset(payload, 0, sizeof payload);
    for (uint16_t index = 0; index < mail_bridge_module.handler_count; index++) {
        const ev_handler *handler = &mail_bridge_module.handlers[index];
        CHECK_EQ_U64(test, handler->entry->tail, EV_TAIL_NONE);
        CHECK_EQ_U64(test, handler->entry->tail_max_bytes, 0);
        CHECK(test, mbridge_test_input_refused(handler->kind, payload, handler->entry->fixed_bytes + 1U));
    }
}

static void t_mail_bridge_out_of_range_value_emits_nothing(ctest_t *test) {
    static sources_message_ready ready;
    static mail_recipient_blob recipient;
    static mail_send_ended ended;
    memset(&ready, 0, sizeof ready);
    ready.channel = 17U;
    CHECK(test, mbridge_test_input_refused(SOURCES_MESSAGE_READY, &ready, sizeof ready));
    ready.channel = 1U;
    ready.text_bytes = 1048577U;
    CHECK(test, mbridge_test_input_refused(SOURCES_MESSAGE_READY, &ready, sizeof ready));
    memset(&recipient, 0, sizeof recipient);
    recipient.channel = 1U;
    CHECK(test, mbridge_test_input_refused(SOURCES_RECIPIENT_BLOB, &recipient, sizeof recipient));
    memset(&ended, 0, sizeof ended);
    ended.outcome = 4U;
    CHECK(test, mbridge_test_input_refused(SOURCES_SEND_ENDED, &ended, sizeof ended));
}

CTEST_SUITE("mail_bridge_input",
            {"mail_bridge_short_length_emits_nothing", t_mail_bridge_short_length_emits_nothing},
            {"mail_bridge_tail_over_limit_emits_nothing", t_mail_bridge_tail_over_limit_emits_nothing},
            {"mail_bridge_out_of_range_value_emits_nothing",
             t_mail_bridge_out_of_range_value_emits_nothing})
