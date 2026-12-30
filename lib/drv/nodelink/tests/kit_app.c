#include <stddef.h>
#include <stdint.h>
#include <string.h>

#include "lib/drv/nodelink/tests/kit.h"

static kit_log kit_log_state;

static void kit_on_order(const ev_view *view, const ev_head *head, const unsigned char *payload, ev_out *out) {
    kit_order order;
    nodework_want want = {.job = 9, .wall_limit_ms = 1000};
    void *place;
    (void)view;
    (void)head;
    memcpy(&order, payload, sizeof order);
    want.key = (nodework_key){.seq = order.seq, .cluster = 1, .epoch = 1};
    want.node = order.node;
    want.verb = order.verb;
    place = ev_reserve(out, KIT_WANT, sizeof want);
    if (place != NULL) {
        memcpy(place, &want, sizeof want);
        ev_commit(out);
    }
}

static void kit_on_input(const ev_view *view, const ev_head *head, const unsigned char *payload, ev_out *out) {
    (void)view;
    (void)head;
    (void)payload;
    (void)out;
}

static void kit_keep_tries(kit_log *log, const unsigned char *bytes, size_t len) {
    for (size_t place = 0; place < len && log->tries < KIT_TRIES; place += sizeof log->seen[0]) {
        memcpy(&log->seen[log->tries], bytes + place, sizeof log->seen[0]);
        log->tries++;
    }
}

static void kit_fold_report(void *state, const ev_head *head, const unsigned char *payload) {
    kit_log *log = state;
    nodework_report report;
    memcpy(&report, payload, sizeof report);
    kit_keep_tries(log, payload + sizeof report, head->len - sizeof report);
    log->numbers[log->reports % KIT_LOG] = report.number;
    log->reports++;
}

static void kit_fold_refused(void *state, const ev_head *head, const unsigned char *payload) {
    kit_log *log = state;
    (void)head;
    memcpy(&log->last_refused, payload, sizeof log->last_refused);
    log->refused++;
}

static void kit_fold_changed(void *state, const ev_head *head, const unsigned char *payload) {
    kit_log *log = state;
    (void)head;
    memcpy(&log->changed[log->changes % KIT_LOG], payload, sizeof log->changed[0]);
    log->changes++;
}

static const ev_field kit_order_fields[] = {
    {.name = "seq", .scalar = EV_U64, .offset = offsetof(kit_order, seq), .count = 1},
    {.name = "node", .scalar = EV_U16, .offset = offsetof(kit_order, node), .count = 1},
    {.name = "verb", .scalar = EV_U8, .offset = offsetof(kit_order, verb), .count = 1},
    {.name = "reserved", .scalar = EV_U8, .role = EV_RESERVED, .offset = offsetof(kit_order, reserved), .count = 5},
};

static const ev_entry kit_order_entry = {
    .name = "head.order", .border = EV_INTERNAL, .use = EV_CONSUMED,
    .fixed_bytes = sizeof(kit_order), .fields = kit_order_fields, .field_count = 4,
};

static const ev_emit kit_order_emits[] = {{.kind = KIT_WANT, .most = 1, .entry = &nodework_want_entry}};

static const ev_handler kit_handlers[] = {
    {KIT_REPORT, sizeof(nodework_report), &nodework_report_entry, kit_on_input, NULL, 0},
    {KIT_REFUSED, sizeof(nodework_refused), &nodework_refused_entry, kit_on_input, NULL, 0},
    {KIT_NODE_CHANGED, sizeof(nodework_node_changed), &nodework_node_changed_entry, kit_on_input, NULL, 0},
    {KIT_ORDER, sizeof(kit_order), &kit_order_entry, kit_on_order, kit_order_emits, 1},
};

static const ev_fold kit_folds[] = {
    {KIT_REPORT, sizeof(nodework_report), &nodework_report_entry, kit_fold_report},
    {KIT_REFUSED, sizeof(nodework_refused), &nodework_refused_entry, kit_fold_refused},
    {KIT_NODE_CHANGED, sizeof(nodework_node_changed), &nodework_node_changed_entry, kit_fold_changed},
};

static const ev_selector kit_selectors[] = {{.name = "head.log", .offset = 0, .bytes = sizeof(kit_log), .folds = kit_folds, .fold_count = 3}};

static const ev_module kit_module = {
    .name = "head.mod", .handlers = kit_handlers, .handler_count = 4,
    .selectors = kit_selectors, .selector_count = 1, .state_bytes = sizeof(kit_log),
};

static const ev_entry *const kit_entries[] = {
    &nodework_report_entry, &nodework_refused_entry, &nodework_node_changed_entry, &nodework_want_entry, &kit_order_entry,
};

static const ev_catalog *const kit_libraries[] = {&nodework_library};

static const ev_catalog kit_catalog = {
    .name = "host.head", .scope = 1, .entries = kit_entries, .entry_count = 5,
    .libraries = kit_libraries, .library_count = 1,
};

static const ev_instance kit_instances[] = {
    {.module = &kit_module, .state = &kit_log_state, .state_bytes = sizeof kit_log_state},
};

static const ev_subsystem kit_subsystems[] = {
    {.name = "head", .catalog = &kit_catalog, .instances = kit_instances, .instance_count = 1},
};

static const ev_kind_ref kit_inputs[] = {
    {KIT_REPORT, &nodework_report_entry},
    {KIT_REFUSED, &nodework_refused_entry},
    {KIT_NODE_CHANGED, &nodework_node_changed_entry},
    {KIT_ORDER, &kit_order_entry},
};

static const ev_kind_ref kit_outlets[] = {{KIT_WANT, &nodework_want_entry}};

static const ev_system kit_system = {
    .name = "host", .subsystems = kit_subsystems, .subsystem_count = 1,
    .inputs = kit_inputs, .input_count = 4, .outlets = kit_outlets, .outlet_count = 1,
    .step_bytes = 4096, .inbox_bytes = 8192, .inbox_inputs = KIT_INBOX_INPUTS,
};

static const ev_system *const kit_systems[] = {&kit_system};

const ev_application nodelink_kit_app = {.name = "headapp", .systems = kit_systems, .system_count = 1};

void kit_app_reset(void) {
    memset(&kit_log_state, 0, sizeof kit_log_state);
}

const kit_log *link_seen(void) {
    return &kit_log_state;
}

uint32_t kit_changes(uint8_t health) {
    uint32_t count = 0;
    for (uint32_t index = 0; index < kit_log_state.changes && index < KIT_LOG; index++) {
        count += kit_log_state.changed[index].health == health ? 1u : 0u;
    }
    return count;
}
