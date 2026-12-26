#include <string.h>

#include "systems/desk/system/tests/desk_sys_kit.h"

void desk_sys_kit_describe_num(desk_sys_kit *kit, uint16_t system_number) {
    memset(kit, 0, sizeof *kit);
    if (system_number != 0u && desk_system_bind(&kit->binding, system_number)) {
        kit->systems[0] = &kit->binding.system;
    } else {
        kit->systems[0] = &desk_system;
    }
    kit->application = (ev_application){
        .name = "desk_app",
        .systems = kit->systems,
        .system_count = 1,
    };
    kit->next_seq = 1u;
    kit->lock_seen = 1u;
    kit->landmark_passed_since_lock = 0u;
    kit->seen_passed_landmark = 0u;
    kit->time_us = INT64_C(1700000000000000);
}

void desk_sys_kit_describe(desk_sys_kit *kit) {
    desk_sys_kit_describe_num(kit, 0u);
}

evplan_rc desk_sys_kit_build(desk_sys_kit *kit, evwire_mode mode) {
    evplan_args args = {
        .application = &kit->application,
        .mode = mode,
        .tables = {
            .kinds = kit->kinds,
            .kind_cap = DESK_KIT_KINDS,
            .refs = kit->refs,
            .ref_cap = DESK_KIT_REFS,
            .instances = kit->instances,
            .instance_cap = DESK_KIT_INSTANCES,
        },
    };
    return evplan_build(&kit->plan, &args, &kit->report);
}

bool desk_sys_kit_open_num(desk_sys_kit *kit, uint16_t system_number) {
    desk_sys_kit_describe_num(kit, system_number);
    return desk_sys_kit_build(kit, EVWIRE_STRICT) == EVPLAN_OK;
}

bool desk_sys_kit_open(desk_sys_kit *kit) {
    return desk_sys_kit_open_num(kit, 0u);
}

void desk_sys_kit_fill(uint8_t *dest, uint32_t count, uint8_t seed) {
    for (uint32_t index = 0; index < count; index++) {
        uint32_t value = ((uint32_t)seed + index) & 0xFFu;
        memcpy(&dest[index], &value, 1u);
    }
}

bool desk_sys_kit_journal_append(desk_sys_kit *kit, const ev_head *head, const unsigned char *payload) {
    uint32_t padded = (head->len + 7u) & ~7u;
    uint32_t total = DESK_KIT_JHEAD_BYTES + padded;
    desk_kit_journal_head entry = {0};
    if (head->len > EV_MAX_PAYLOAD_BYTES || total > DESK_KIT_JOURNAL_BYTES - kit->journal_used) return false;
    entry.kind = head->kind;
    entry.len = head->len;
    entry.time_us = head->time_us;
    entry.seq = head->seq;
    entry.cause = head->cause;
    memcpy(kit->journal + kit->journal_used, &entry, sizeof entry);
    if (head->len > 0u) memcpy(kit->journal + kit->journal_used + sizeof entry, payload, head->len);
    kit->journal_used += total;
    return true;
}

bool desk_sys_kit_enqueue(desk_sys_kit *kit, uint16_t kind, const void *payload, uint32_t len) {
    uint32_t slot;
    desk_kit_queued *item;
    if (kit->queue_count >= DESK_KIT_QUEUE_CAP || len > DESK_KIT_PAYLOAD_MAX) return false;
    slot = (kit->queue_head + kit->queue_count) % DESK_KIT_QUEUE_CAP;
    item = &kit->queue[slot];
    item->kind = kind;
    item->reserved = 0u;
    item->len = len;
    item->time_us = kit->time_us;
    if (len > 0u && payload != NULL) memcpy(item->payload, payload, len);
    kit->queue_count += 1u;
    return true;
}

static const void *desk_sys_kit_selector(const desk_sys_kit *kit, const char *name) {
    uint16_t index = evplan_selector_named(&kit->plan, 0u, name);
    if (index == EVPLAN_NONE) return NULL;
    return evplan_state(&kit->plan, 0u, index, NULL);
}

const input_state *desk_sys_kit_input(const desk_sys_kit *kit) {
    return desk_sys_kit_selector(kit, "guest.input");
}

const screen_state *desk_sys_kit_screen(const desk_sys_kit *kit) {
    return desk_sys_kit_selector(kit, "guest.screen");
}

const console_lock_state *desk_sys_kit_console(const desk_sys_kit *kit) {
    return desk_sys_kit_selector(kit, "guest.console_lock");
}

const guest_gate_state *desk_sys_kit_gate(const desk_sys_kit *kit) {
    return desk_sys_kit_selector(kit, "guest.guest_gate");
}

const run_state *desk_sys_kit_run(const desk_sys_kit *kit) {
    return desk_sys_kit_selector(kit, "work.run");
}

const page_run_state *desk_sys_kit_page_run(const desk_sys_kit *kit) {
    return desk_sys_kit_selector(kit, "work.page_run");
}

const verify_state *desk_sys_kit_verify(const desk_sys_kit *kit) {
    return desk_sys_kit_selector(kit, "work.verify");
}

const evidence_state *desk_sys_kit_evidence(const desk_sys_kit *kit) {
    return desk_sys_kit_selector(kit, "work.evidence");
}

const landmark_check_state *desk_sys_kit_landmark_check(const desk_sys_kit *kit) {
    return desk_sys_kit_selector(kit, "work.landmark_check");
}

const site_rest_state *desk_sys_kit_site_rest(const desk_sys_kit *kit) {
    return desk_sys_kit_selector(kit, "work.site_rest");
}

const club_calls_state *desk_sys_kit_club_calls(const desk_sys_kit *kit) {
    return desk_sys_kit_selector(kit, "work.club_calls");
}

const content_bind_state *desk_sys_kit_content_bind(const desk_sys_kit *kit) {
    return desk_sys_kit_selector(kit, "work.content_bind");
}

const verify_client_state *desk_sys_kit_verify_client(const desk_sys_kit *kit) {
    return desk_sys_kit_selector(kit, "work.verify_client");
}

const outcall_calls *desk_sys_kit_outcall(const desk_sys_kit *kit) {
    return desk_sys_kit_selector(kit, "outcall.calls");
}

bool desk_sys_kit_journal_has_bytes(const desk_sys_kit *kit, const void *needle, size_t nlen) {
    if (needle == NULL || nlen == 0u || kit->journal_used < nlen) return false;
    for (uint32_t pos = 0u; pos + nlen <= kit->journal_used; pos++) {
        if (memcmp(kit->journal + pos, needle, nlen) == 0) return true;
    }
    return false;
}

bool desk_sys_kit_journal_has(const desk_sys_kit *kit, const char *needle) {
    return needle != NULL && desk_sys_kit_journal_has_bytes(kit, needle, strlen(needle));
}
