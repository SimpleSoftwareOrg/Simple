#include <stdint.h>
#include <string.h>

#include "ctest/ctest.h"
#include "systems/posting/assist/manual_ask/tests/manual_ask_bench.h"

static manual_ask_state manual_ask_audit_caps_state;
static manual_ask_state manual_ask_audit_caps_saved;
static unsigned char manual_ask_audit_caps_buf[128];

static void manual_ask_audit_caps_reset(void) {
    manual_ask_init(&manual_ask_audit_caps_state);
}

static void manual_ask_audit_caps_save(void) {
    memcpy(&manual_ask_audit_caps_saved, &manual_ask_audit_caps_state, sizeof manual_ask_audit_caps_state);
}

static bool manual_ask_audit_caps_unapplied_bumped(void) {
    uint32_t before = manual_ask_audit_caps_saved.unapplied;
    uint32_t after = manual_ask_audit_caps_state.unapplied;
    bool same;
    if (after != before + 1u) return false;
    manual_ask_audit_caps_state.unapplied = before;
    same = memcmp(&manual_ask_audit_caps_saved, &manual_ask_audit_caps_state,
                  sizeof manual_ask_audit_caps_state) == 0;
    manual_ask_audit_caps_state.unapplied = after;
    return same;
}

static bool manual_ask_audit_caps_add_editor(uint32_t person, uint8_t role) {
    editorial_posting_editor_set item = {.person = person, .role = role};
    ev_head head = {.kind = EDITORIAL_POSTING_EDITOR_SET, .len = sizeof item, .time_us = 100};
    return manual_ask_fold(&manual_ask_audit_caps_state, &head, &item);
}

static bool manual_ask_audit_caps_add_approver(uint32_t person) {
    editorial_posting_approver_set item = {.person = person, .enabled = 1u};
    ev_head head = {.kind = EDITORIAL_POSTING_APPROVER_SET, .len = sizeof item, .time_us = 100};
    return manual_ask_fold(&manual_ask_audit_caps_state, &head, &item);
}

static bool manual_ask_audit_caps_add_site(uint8_t channel, const char *name) {
    editorial_channel_set item = {.channel = channel, .mode = 2u, .enabled = 1u, .name_bytes = 3u};
    size_t len = strlen(name);
    ev_head head = {.kind = EDITORIAL_CHANNEL_SET, .len = (uint32_t)(sizeof item + len), .time_us = 100};
    item.name_bytes = (uint8_t)len;
    memcpy(manual_ask_audit_caps_buf, &item, sizeof item);
    memcpy(manual_ask_audit_caps_buf + sizeof item, name, len);
    return manual_ask_fold(&manual_ask_audit_caps_state, &head, manual_ask_audit_caps_buf);
}

static bool manual_ask_audit_caps_add_audit(uint8_t pub_tag) {
    assist_manual_audited item = {.call_conn = 9u, .person = 5u, .action = 0u, .caller = 1u,
                                  .outcome = 1u, .reason = 0u};
    ev_head head = {.kind = ASSIST_MANUAL_AUDITED, .len = sizeof item, .time_us = 100};
    memset(item.pub_id, pub_tag, sizeof item.pub_id);
    return manual_ask_fold(&manual_ask_audit_caps_state, &head, &item);
}

static void t_manual_ask_audit_caps_editors_128_allowed_129_dropped(ctest_t *test) {
    uint32_t idx;
    manual_ask_audit_caps_reset();
    for (idx = 1u; idx <= 128u; idx++) CHECK(test, manual_ask_audit_caps_add_editor(idx, 2u));
    CHECK_EQ_U64(test, manual_ask_audit_caps_state.editor_count, 128u);
    CHECK_EQ_U64(test, manual_ask_audit_caps_state.unapplied, 0u);
    CHECK_EQ_U64(test, manual_ask_role_of(&manual_ask_audit_caps_state, 128u), 2u);
    manual_ask_audit_caps_save();
    CHECK(test, manual_ask_audit_caps_add_editor(129u, 2u));
    CHECK_EQ_U64(test, manual_ask_audit_caps_state.editor_count, 128u);
    CHECK_EQ_U64(test, manual_ask_role_of(&manual_ask_audit_caps_state, 129u), 0u);
    CHECK(test, manual_ask_audit_caps_unapplied_bumped());
}

static void t_manual_ask_audit_caps_approvers_64_allowed_65_dropped(ctest_t *test) {
    uint32_t idx;
    manual_ask_audit_caps_reset();
    for (idx = 1u; idx <= 64u; idx++) CHECK(test, manual_ask_audit_caps_add_approver(idx));
    CHECK_EQ_U64(test, manual_ask_audit_caps_state.approver_count, 64u);
    CHECK_EQ_U64(test, manual_ask_audit_caps_state.unapplied, 0u);
    CHECK(test, manual_ask_is_approver(&manual_ask_audit_caps_state, 64u));
    manual_ask_audit_caps_save();
    CHECK(test, manual_ask_audit_caps_add_approver(65u));
    CHECK_EQ_U64(test, manual_ask_audit_caps_state.approver_count, 64u);
    CHECK(test, !manual_ask_is_approver(&manual_ask_audit_caps_state, 65u));
    CHECK(test, manual_ask_audit_caps_unapplied_bumped());
}

static void t_manual_ask_audit_caps_sites_16_allowed_17_dropped(ctest_t *test) {
    uint8_t channel;
    const manual_ask_site *site = &manual_ask_audit_caps_state.sites[15];
    manual_ask_audit_caps_reset();
    for (channel = 1u; channel <= 16u; channel++) CHECK(test, manual_ask_audit_caps_add_site(channel, "top"));
    CHECK_EQ_U64(test, manual_ask_unapplied_count(&manual_ask_audit_caps_state), 0u);
    CHECK_EQ_U64(test, site->used, 1u);
    CHECK_EQ_U64(test, site->len, 3u);
    CHECK_EQ_MEM(test, site->name, site->len, "top", 3u);
    manual_ask_audit_caps_save();
    CHECK(test, manual_ask_audit_caps_add_site(17u, "top"));
    CHECK(test, manual_ask_audit_caps_unapplied_bumped());
    CHECK_EQ_U64(test, site->len, 3u);
    CHECK_EQ_MEM(test, site->name, site->len, "top", 3u);
}

static void t_manual_ask_audit_caps_audit_ring_64_and_65_wraps(ctest_t *test) {
    uint32_t idx;
    const assist_manual_audited *last;
    manual_ask_audit_caps_reset();
    for (idx = 1u; idx <= 64u; idx++) CHECK(test, manual_ask_audit_caps_add_audit((uint8_t)idx));
    CHECK_EQ_U64(test, manual_ask_audit_caps_state.audit_count, 64u);
    CHECK_EQ_U64(test, manual_ask_audit_caps_state.audit_total, 64u);
    last = manual_ask_audit_last(&manual_ask_audit_caps_state);
    CHECK(test, last != NULL);
    CHECK_EQ_U64(test, last->pub_id[0], 64u);
    CHECK(test, manual_ask_audit_caps_add_audit(65u));
    CHECK_EQ_U64(test, manual_ask_audit_caps_state.audit_count, 64u);
    CHECK_EQ_U64(test, manual_ask_audit_caps_state.audit_total, 65u);
    CHECK_EQ_U64(test, manual_ask_audit_caps_state.audits[0].pub_id[0], 65u);
    CHECK_EQ_U64(test, manual_ask_audit_caps_state.audits[63].pub_id[0], 64u);
    last = manual_ask_audit_last(&manual_ask_audit_caps_state);
    CHECK(test, last != NULL);
    CHECK_EQ_U64(test, last->pub_id[0], 65u);
}

static void t_manual_ask_audit_caps_audit_total_saturates(ctest_t *test) {
    manual_ask_audit_caps_reset();
    manual_ask_audit_caps_state.audit_total = UINT32_MAX;
    CHECK(test, manual_ask_audit_caps_add_audit(1u));
    CHECK_EQ_U64(test, manual_ask_audit_caps_state.audit_total, UINT32_MAX);
    CHECK_EQ_U64(test, manual_ask_audit_caps_state.audit_count, 1u);
}

static void t_manual_ask_audit_caps_unapplied_saturates(ctest_t *test) {
    ev_head head = {.kind = 65535u, .len = 8u, .time_us = 100};
    manual_ask_audit_caps_reset();
    manual_ask_audit_caps_state.unapplied = UINT32_MAX;
    memset(manual_ask_audit_caps_buf, 0, 8u);
    CHECK(test, !manual_ask_fold(&manual_ask_audit_caps_state, &head, manual_ask_audit_caps_buf));
    CHECK_EQ_U64(test, manual_ask_unapplied_count(&manual_ask_audit_caps_state), UINT32_MAX);
}

CTEST_SUITE("manual_ask_audit_caps",
            {"editors_128_allowed_129_dropped", t_manual_ask_audit_caps_editors_128_allowed_129_dropped},
            {"approvers_64_allowed_65_dropped", t_manual_ask_audit_caps_approvers_64_allowed_65_dropped},
            {"sites_16_allowed_17_dropped", t_manual_ask_audit_caps_sites_16_allowed_17_dropped},
            {"audit_ring_64_and_65_wraps", t_manual_ask_audit_caps_audit_ring_64_and_65_wraps},
            {"audit_total_saturates", t_manual_ask_audit_caps_audit_total_saturates},
            {"unapplied_saturates", t_manual_ask_audit_caps_unapplied_saturates})
