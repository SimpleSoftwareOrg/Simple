#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>
#include <string.h>

#include "ctest/ctest.h"
#include "lib/rt/evhost/tests/kit.h"

static uint32_t orders_acted;
static uint32_t flags_acted;
static evhost_report report;

static ev_module audit_module;
static ev_instance audit_instance;
static ev_subsystem audit_subsystem;
static ev_system audit_system;
static const ev_system *early_systems[3];
static ev_application early_application;

static void auditor_on_order(const ev_view *view, const ev_head *head, const unsigned char *payload, ev_out *out) {
    (void)view;
    (void)payload;
    (void)out;
    if (head->kind == AUDIT_ORDER) orders_acted++;
    if (head->kind == AUDIT_FLAG) flags_acted++;
}

static void auditor_on_started(const ev_view *view, const ev_head *head, const unsigned char *payload, ev_out *out) {
    (void)view;
    (void)head;
    (void)payload;
    (void)out;
}

static const ev_handler deaf_handlers[] = {
    {.kind = EV_KIND_STARTED, .least = sizeof(ev_started), .entry = &ev_rt_started_entry, .handle = auditor_on_started},
};

static const ev_handler order_handlers[] = {
    {.kind = AUDIT_ORDER, .least = sizeof(pair_note), .entry = &desk_order_entry, .handle = auditor_on_order},
};

static const ev_module deaf_module = {.name = "log.keeper", .handlers = deaf_handlers, .handler_count = 1};

static const ev_application *with_audit_module(const ev_application *from, const ev_module *module) {
    early_application = *from;
    memcpy(early_systems, from->systems, sizeof early_systems);
    audit_system = *early_systems[AUDIT];
    audit_subsystem = audit_system.subsystems[0];
    audit_instance = audit_subsystem.instances[0];
    audit_instance.module = module;
    if (module->state_bytes == 0) audit_instance.state = NULL;
    audit_instance.state_bytes = module->state_bytes;
    audit_subsystem.instances = &audit_instance;
    audit_system.subsystems = &audit_subsystem;
    early_systems[AUDIT] = &audit_system;
    early_application.systems = early_systems;
    return &early_application;
}

static const ev_application *deaf_application(void) {
    return with_audit_module(&trio_late_application, &deaf_module);
}

static const ev_application *acting_application(void) {
    audit_module = log_keeper_module;
    audit_module.handlers = order_handlers;
    audit_module.handler_count = 1;
    return with_audit_module(&trio_late_application, &audit_module);
}

static const ev_application *flag_acting_application(void) {
    static ev_handler handlers[1];
    const ev_application *after = pair_after_application();
    handlers[0] = (ev_handler){.kind = AUDIT_FLAG, .least = sizeof(pair_note),
                               .entry = after->systems[AUDIT]->foreign->entries[1], .handle = auditor_on_order};
    audit_module = log_keeper_module;
    audit_module.handlers = handlers;
    audit_module.handler_count = 1;
    return with_audit_module(after, &audit_module);
}

static void begin(void) {
    evhost_kit_reset();
    orders_acted = 0;
    flags_acted = 0;
}

static evhost_rc open_as(const ev_application *application) {
    evhost_config config = evhost_kit_config(application);
    return evhost_kit_open(&config, &report);
}

static void order_and_close(ctest_t *test, const ev_application *application, uint64_t value) {
    CHECK_EQ_I64(test, open_as(application), EVHOST_OK);
    CHECK_EQ_U64(test, report.skipped, 0);
    CHECK_EQ_I64(test, evhost_kit_ask(value, ACT_ORDER), EVHOST_OK);
    CHECK_EQ_I64(test, kit_drain(NULL), EVHOST_IDLE);
    CHECK_EQ_U64(test, evlink_pending(&kit_host.links, AUDIT), 0);
    evhost_close(&kit_host);
}

static void t_a_route_that_nobody_reads_is_refused_at_the_start(ctest_t *test) {
    begin();
    CHECK_EQ_I64(test, open_as(deaf_application()), EVHOST_WIRING);
    CHECK_EQ_I64(test, report.wiring.finding, EVWIRE_NO_SUBSCRIBER);
    CHECK_EQ_U64(test, report.wiring.system, AUDIT);
    CHECK_EQ_U64(test, report.wiring.kind, AUDIT_ORDER);
    CHECK_EQ_U64(test, kit_file_size(), 0);
}

static void t_a_folded_route_takes_its_handler_later_and_goes_back(ctest_t *test) {
    begin();
    order_and_close(test, &trio_late_application, 3);
    order_and_close(test, acting_application(), 5);
    CHECK_EQ_U64(test, orders_acted, 1);
    CHECK_EQ_U64(test, pair_audit_state()->orders, 2);
    CHECK_EQ_U64(test, pair_audit_state()->order_sum, 8);
    order_and_close(test, &trio_late_application, 7);
    CHECK_EQ_U64(test, orders_acted, 1);
    CHECK_EQ_U64(test, pair_audit_state()->order_sum, 15);
}

static void t_a_recorded_only_route_needs_no_reader_and_takes_one_later(ctest_t *test) {
    begin();
    order_and_close(test, pair_after_application(), 3);
    CHECK_EQ_U64(test, kit_count_kind(kit_walk(), AUDIT, AUDIT_FLAG), 1);
    order_and_close(test, flag_acting_application(), 5);
    CHECK_EQ_U64(test, kit_count_kind(kit_walk(), AUDIT, AUDIT_FLAG), 2);
    CHECK_EQ_U64(test, flags_acted, 1);
    order_and_close(test, pair_after_application(), 7);
    CHECK_EQ_U64(test, kit_count_kind(kit_walk(), AUDIT, AUDIT_FLAG), 3);
    CHECK_EQ_U64(test, flags_acted, 1);
}

CTEST_SUITE("evhost_early_route",
            {"a_route_that_nobody_reads_is_refused_at_the_start", t_a_route_that_nobody_reads_is_refused_at_the_start},
            {"a_folded_route_takes_its_handler_later_and_goes_back",
             t_a_folded_route_takes_its_handler_later_and_goes_back},
            {"a_recorded_only_route_needs_no_reader_and_takes_one_later",
             t_a_recorded_only_route_needs_no_reader_and_takes_one_later})
