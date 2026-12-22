#include <stdbool.h>
#include <stdint.h>
#include <string.h>

#include "ctest/ctest.h"
#include "systems/posting/assist/desk_ask/tests/desk_ask_bench.h"

static desk_ask_state desk_ask_audit_settings_state;
static desk_ask_state desk_ask_audit_settings_saved;

static void desk_ask_audit_settings_reset(void) {
    desk_ask_init(&desk_ask_audit_settings_state);
    memcpy(&desk_ask_audit_settings_saved, &desk_ask_audit_settings_state,
           sizeof desk_ask_audit_settings_state);
}

static bool desk_ask_audit_settings_unapplied_bumped(void) {
    uint32_t before = desk_ask_audit_settings_saved.unapplied;
    uint32_t after = desk_ask_audit_settings_state.unapplied;
    bool same;
    if (after != before + 1u) return false;
    desk_ask_audit_settings_state.unapplied = before;
    same = memcmp(&desk_ask_audit_settings_saved, &desk_ask_audit_settings_state,
                  sizeof desk_ask_audit_settings_state) == 0;
    desk_ask_audit_settings_state.unapplied = after;
    return same;
}

static void desk_ask_audit_settings_expect(ctest_t *test, uint16_t kind,
                                           const void *payload, uint32_t len) {
    ev_head head = {.kind = kind, .len = len, .seq = 1u};
    bool result;
    desk_ask_audit_settings_reset();
    result = desk_ask_fold(&desk_ask_audit_settings_state, &head, payload);
    CHECK(test, result);
    CHECK(test, desk_ask_audit_settings_unapplied_bumped());
}

static void t_desk_ask_audit_settings_caller_person_zero(ctest_t *test) {
    assist_desk_caller_set item = {.person = 0u, .enabled = 1u};
    desk_ask_audit_settings_expect(test, ASSIST_DESK_CALLER_SET, &item, sizeof item);
}

static void t_desk_ask_audit_settings_caller_reserved_nonzero(ctest_t *test) {
    assist_desk_caller_set item = {.person = 5u, .enabled = 1u};
    item.reserved[0] = 1u;
    desk_ask_audit_settings_expect(test, ASSIST_DESK_CALLER_SET, &item, sizeof item);
}

static void t_desk_ask_audit_settings_site_id_zero(ctest_t *test) {
    assist_desk_site_set item = {.site_id = 0u, .channel = 1u, .flags = 1u};
    desk_ask_audit_settings_expect(test, ASSIST_DESK_SITE_SET, &item, sizeof item);
}

static void t_desk_ask_audit_settings_site_channel_zero(ctest_t *test) {
    assist_desk_site_set item = {.site_id = 1u, .channel = 0u, .flags = 1u};
    desk_ask_audit_settings_expect(test, ASSIST_DESK_SITE_SET, &item, sizeof item);
}

static void t_desk_ask_audit_settings_site_channel_seventeen(ctest_t *test) {
    assist_desk_site_set item = {.site_id = 1u, .channel = 17u, .flags = 1u};
    desk_ask_audit_settings_expect(test, ASSIST_DESK_SITE_SET, &item, sizeof item);
}

static void t_desk_ask_audit_settings_site_flags_four(ctest_t *test) {
    assist_desk_site_set item = {.site_id = 1u, .channel = 1u, .flags = 4u};
    desk_ask_audit_settings_expect(test, ASSIST_DESK_SITE_SET, &item, sizeof item);
}

static void t_desk_ask_audit_settings_site_reserved_nonzero(ctest_t *test) {
    assist_desk_site_set item = {.site_id = 1u, .channel = 1u, .flags = 1u};
    item.reserved[0] = 1u;
    desk_ask_audit_settings_expect(test, ASSIST_DESK_SITE_SET, &item, sizeof item);
}

static void t_desk_ask_audit_settings_lease_minutes_zero(ctest_t *test) {
    assist_desk_lease_minutes_set item = {.lease_minutes = 0u};
    desk_ask_audit_settings_expect(test, ASSIST_DESK_LEASE_MINUTES_SET, &item, sizeof item);
}

static void t_desk_ask_audit_settings_lease_minutes_121(ctest_t *test) {
    assist_desk_lease_minutes_set item = {.lease_minutes = 121u};
    desk_ask_audit_settings_expect(test, ASSIST_DESK_LEASE_MINUTES_SET, &item, sizeof item);
}

static void t_desk_ask_audit_settings_lease_minutes_reserved_nonzero(ctest_t *test) {
    assist_desk_lease_minutes_set item = {.lease_minutes = 30u};
    item.reserved[0] = 1u;
    desk_ask_audit_settings_expect(test, ASSIST_DESK_LEASE_MINUTES_SET, &item, sizeof item);
}

CTEST_SUITE("desk_ask_audit_settings",
            {"settings_caller_person_zero", t_desk_ask_audit_settings_caller_person_zero},
            {"settings_caller_reserved_nonzero", t_desk_ask_audit_settings_caller_reserved_nonzero},
            {"settings_site_id_zero", t_desk_ask_audit_settings_site_id_zero},
            {"settings_site_channel_zero", t_desk_ask_audit_settings_site_channel_zero},
            {"settings_site_channel_seventeen", t_desk_ask_audit_settings_site_channel_seventeen},
            {"settings_site_flags_four", t_desk_ask_audit_settings_site_flags_four},
            {"settings_site_reserved_nonzero", t_desk_ask_audit_settings_site_reserved_nonzero},
            {"settings_lease_minutes_zero", t_desk_ask_audit_settings_lease_minutes_zero},
            {"settings_lease_minutes_121", t_desk_ask_audit_settings_lease_minutes_121},
            {"settings_lease_minutes_reserved_nonzero",
             t_desk_ask_audit_settings_lease_minutes_reserved_nonzero})
