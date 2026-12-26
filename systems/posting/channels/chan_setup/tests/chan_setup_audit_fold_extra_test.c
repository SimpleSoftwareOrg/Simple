#include <stdint.h>
#include <string.h>

#include "ctest/ctest.h"
#include "systems/posting/channels/chan_setup/tests/chan_setup_audit_kit.h"

static chan_setup_state chan_setup_audit_fold_extra_state;
static unsigned char chan_setup_audit_fold_extra_buf[512];

static void chan_setup_audit_fold_extra_reset(void) {
    memset(&chan_setup_audit_fold_extra_state, 0, sizeof chan_setup_audit_fold_extra_state);
    memset(chan_setup_audit_fold_extra_buf, 0, sizeof chan_setup_audit_fold_extra_buf);
}

static bool chan_setup_audit_fold_extra_event(uint16_t kind, const void *payload, uint32_t len, int64_t time_us) {
    ev_head head = {0};
    head.kind = kind;
    head.len = len;
    head.time_us = time_us;
    return chan_setup_fold(&chan_setup_audit_fold_extra_state, &head, payload);
}

static bool chan_setup_audit_fold_extra_add_person(uint32_t person, const char *name, const char *email,
                                                   int64_t time_us) {
    people_added event = {0};
    size_t name_len = name == NULL ? 0u : strlen(name);
    size_t email_len = email == NULL ? 0u : strlen(email);
    event.person = person;
    event.name_bytes = (uint16_t)name_len;
    event.email_bytes = (uint16_t)email_len;
    memcpy(chan_setup_audit_fold_extra_buf, &event, sizeof event);
    if (name_len > 0u) memcpy(chan_setup_audit_fold_extra_buf + sizeof event, name, name_len);
    if (email_len > 0u) memcpy(chan_setup_audit_fold_extra_buf + sizeof event + name_len, email, email_len);
    return chan_setup_audit_fold_extra_event(POSTING_FOREIGN_PEOPLE_ADDED, chan_setup_audit_fold_extra_buf,
                                             (uint32_t)(sizeof event + name_len + email_len), time_us);
}

static bool chan_setup_audit_fold_extra_seed_one(const char *email, int64_t time_us) {
    people_owners_seeded event = {0};
    size_t email_len = strlen(email);
    event.count = 1u;
    event.email_1_bytes = (uint8_t)email_len;
    memcpy(chan_setup_audit_fold_extra_buf, &event, sizeof event);
    memcpy(chan_setup_audit_fold_extra_buf + sizeof event, email, email_len);
    return chan_setup_audit_fold_extra_event(POSTING_FOREIGN_PEOPLE_OWNERS_SEEDED,
                                             chan_setup_audit_fold_extra_buf,
                                             (uint32_t)(sizeof event + email_len), time_us);
}

static void t_chan_setup_audit_fold_audited_invalid_fields_dropped(ctest_t *test) {
    static const channels_setup_audited cases[] = {
        {.action = 160u, .caller = 1u, .setting_kind = 1u, .outcome = 1u, .reason = 0u},
        {.caller = 6u, .setting_kind = 1u, .outcome = 1u, .reason = 0u},
        {.caller = 1u, .setting_kind = 16u, .outcome = 1u, .reason = 0u},
        {.caller = 1u, .setting_kind = 1u, .outcome = 0u, .reason = 0u},
        {.caller = 1u, .setting_kind = 1u, .outcome = 5u, .reason = 0u},
        {.caller = 1u, .setting_kind = 1u, .outcome = 1u, .reason = 64u},
        {.caller = 1u, .setting_kind = 1u, .outcome = 1u, .reason = 0u, .reserved = {1u, 0u, 0u, 0u, 0u, 0u}}
    };
    size_t index;
    chan_setup_audit_fold_extra_reset();
    for (index = 0u; index < sizeof cases / sizeof cases[0]; index++) {
        CHECK(test, chan_setup_audit_fold_extra_event(CHANNELS_SETUP_AUDITED, &cases[index],
                                                       sizeof cases[index], 100));
        CHECK_EQ_U64(test, chan_setup_unapplied_count(&chan_setup_audit_fold_extra_state), index + 1u);
    }
    CHECK_EQ_U64(test, chan_setup_audit_total(&chan_setup_audit_fold_extra_state), 0u);
    CHECK(test, chan_setup_audit_last(&chan_setup_audit_fold_extra_state) == NULL);
}

static void t_chan_setup_audit_fold_audited_workers_kept(ctest_t *test) {
    channels_setup_audited event = {.caller = 4u, .setting_kind = 1u, .outcome = 1u};
    chan_setup_audit_fold_extra_reset();
    CHECK(test, chan_setup_audit_fold_extra_event(CHANNELS_SETUP_AUDITED, &event, sizeof event, 100));
    event.caller = 5u;
    CHECK(test, chan_setup_audit_fold_extra_event(CHANNELS_SETUP_AUDITED, &event, sizeof event, 100));
    CHECK_EQ_U64(test, chan_setup_audit_total(&chan_setup_audit_fold_extra_state), 2u);
    CHECK_EQ_U64(test, chan_setup_unapplied_count(&chan_setup_audit_fold_extra_state), 0u);
}

static void t_chan_setup_audit_fold_audited_wrong_length_dropped(ctest_t *test) {
    channels_setup_audited event = {.caller = 1u, .setting_kind = 1u, .outcome = 1u};
    chan_setup_audit_fold_extra_reset();
    memcpy(chan_setup_audit_fold_extra_buf, &event, sizeof event);
    CHECK(test, !chan_setup_audit_fold_extra_event(CHANNELS_SETUP_AUDITED, chan_setup_audit_fold_extra_buf,
                                                   (uint32_t)(sizeof event - 1u), 100));
    CHECK_EQ_U64(test, chan_setup_unapplied_count(&chan_setup_audit_fold_extra_state), 1u);
    CHECK_EQ_U64(test, chan_setup_audit_total(&chan_setup_audit_fold_extra_state), 0u);
}

static void t_chan_setup_audit_fold_audited_ring_cap_keeps_last(ctest_t *test) {
    uint32_t index;
    const channels_setup_audited *last;
    chan_setup_audit_fold_extra_reset();
    for (index = 1u; index <= 65u; index++) {
        channels_setup_audited event = {.caller = 1u, .setting_kind = 1u, .outcome = 1u, .person = index};
        CHECK(test, chan_setup_audit_fold_extra_event(CHANNELS_SETUP_AUDITED, &event, sizeof event, 100));
    }
    CHECK_EQ_U64(test, chan_setup_audit_total(&chan_setup_audit_fold_extra_state), 65u);
    CHECK_EQ_U64(test, chan_setup_audit_fold_extra_state.audit_count, 64u);
    last = chan_setup_audit_last(&chan_setup_audit_fold_extra_state);
    CHECK(test, last != NULL);
    if (last != NULL) CHECK_EQ_U64(test, last->person, 65u);
}

static void t_chan_setup_audit_is_owner_rejects_invalid_ticket(ctest_t *test) {
    call_ticket ticket = {.caller = 1u, .person = 1u};
    chan_setup_audit_fold_extra_reset();
    CHECK(test, chan_setup_audit_fold_extra_seed_one("owner@venue-example.test", 100));
    CHECK(test, chan_setup_audit_fold_extra_add_person(1u, "Owner", "owner@venue-example.test", 100));
    CHECK(test, chan_setup_is_owner(&chan_setup_audit_fold_extra_state, &ticket));
    ticket.caller = 2u;
    CHECK(test, !chan_setup_is_owner(&chan_setup_audit_fold_extra_state, &ticket));
    ticket.caller = 1u;
    ticket.person = 0u;
    CHECK(test, !chan_setup_is_owner(&chan_setup_audit_fold_extra_state, &ticket));
    ticket.person = 129u;
    CHECK(test, !chan_setup_is_owner(&chan_setup_audit_fold_extra_state, &ticket));
    ticket.person = 2u;
    CHECK(test, !chan_setup_is_owner(&chan_setup_audit_fold_extra_state, &ticket));
    CHECK(test, !chan_setup_is_owner(NULL, &ticket));
}

static void t_chan_setup_audit_is_owner_removed_and_case_insensitive(ctest_t *test) {
    call_ticket ticket = {.caller = 1u, .person = 1u};
    people_removed removed = {.person = 1u};
    chan_setup_audit_fold_extra_reset();
    CHECK(test, chan_setup_audit_fold_extra_seed_one("Owner@Venue-Example.Test", 100));
    CHECK(test, chan_setup_audit_fold_extra_add_person(1u, "Owner", "owner@venue-example.test", 100));
    CHECK(test, chan_setup_is_owner(&chan_setup_audit_fold_extra_state, &ticket));
    CHECK(test, chan_setup_audit_fold_extra_event(POSTING_FOREIGN_PEOPLE_REMOVED, &removed, sizeof removed, 200));
    CHECK(test, !chan_setup_is_owner(&chan_setup_audit_fold_extra_state, &ticket));
}

CTEST_SUITE("chan_setup_audit_fold_extra",
            {"fold_audited_invalid_fields_dropped", t_chan_setup_audit_fold_audited_invalid_fields_dropped},
            {"fold_audited_workers_kept", t_chan_setup_audit_fold_audited_workers_kept},
            {"fold_audited_wrong_length_dropped", t_chan_setup_audit_fold_audited_wrong_length_dropped},
            {"fold_audited_ring_cap_keeps_last", t_chan_setup_audit_fold_audited_ring_cap_keeps_last},
            {"is_owner_rejects_invalid_ticket", t_chan_setup_audit_is_owner_rejects_invalid_ticket},
            {"is_owner_removed_and_case_insensitive",
             t_chan_setup_audit_is_owner_removed_and_case_insensitive})
