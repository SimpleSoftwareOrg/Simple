#include <stdint.h>
#include <string.h>

#include "ctest/ctest.h"
#include "systems/inbox/sources/sources_setup/tests/sources_setup_bench.h"

static sources_setup_roles_book sources_setup_audit_events_roles;
static sources_setup_roles_book sources_setup_audit_events_roles_before;
static sources_setup_roles_book sources_setup_audit_events_roles_after;
static sources_setup_audit_book sources_setup_audit_events_audit;
static sources_setup_audit_book sources_setup_audit_events_audit_before;
static sources_setup_config_book sources_setup_audit_events_config;
static _Alignas(8) unsigned char sources_setup_audit_events_buf[512];
static uint64_t sources_setup_audit_events_seq;

static void sources_setup_audit_events_reset(void) {
    memset(&sources_setup_audit_events_roles, 0, sizeof sources_setup_audit_events_roles);
    memset(&sources_setup_audit_events_audit, 0, sizeof sources_setup_audit_events_audit);
    memset(&sources_setup_audit_events_config, 0, sizeof sources_setup_audit_events_config);
    memset(sources_setup_audit_events_buf, 0, sizeof sources_setup_audit_events_buf);
    sources_setup_audit_events_seq = 10U;
}

static bool sources_setup_audit_events_direct(void *state, uint16_t kind, const void *payload, uint32_t len) {
    const ev_module *module = &sources_setup_module;
    ev_head head = {.len = len, .kind = kind, .cause = sources_setup_audit_events_seq};
    for (uint32_t selector = 0; selector < module->selector_count; selector++) {
        const ev_selector *found = &module->selectors[selector];
        for (uint32_t index = 0; index < found->fold_count; index++) {
            if (found->folds[index].kind != kind) continue;
            if (found->folds[index].fold == NULL) return false;
            found->folds[index].fold(state, &head, payload);
            return true;
        }
    }
    return false;
}

static bool sources_setup_audit_events_roles_rejected(ctest_t *test, uint16_t kind,
                                                      const void *payload, uint32_t len) {
    uint32_t after;
    memcpy(&sources_setup_audit_events_roles_before, &sources_setup_audit_events_roles,
           sizeof sources_setup_audit_events_roles_before);
    CHECK(test, sources_setup_audit_events_direct(&sources_setup_audit_events_roles, kind, payload, len));
    memcpy(&sources_setup_audit_events_roles_after, &sources_setup_audit_events_roles,
           sizeof sources_setup_audit_events_roles_after);
    after = sources_setup_audit_events_roles_after.unapplied;
    CHECK_EQ_U64(test, after, sources_setup_audit_events_roles_before.unapplied + 1U);
    sources_setup_audit_events_roles_before.unapplied = 0U;
    sources_setup_audit_events_roles_after.unapplied = 0U;
    CHECK_EQ_MEM(test, &sources_setup_audit_events_roles_before, sizeof sources_setup_audit_events_roles_before,
                 &sources_setup_audit_events_roles_after, sizeof sources_setup_audit_events_roles_after);
    return true;
}

static bool sources_setup_audit_events_audit_rejected(ctest_t *test, const sources_setup_viewed *event) {
    memcpy(&sources_setup_audit_events_audit_before, &sources_setup_audit_events_audit,
           sizeof sources_setup_audit_events_audit_before);
    CHECK(test, sources_setup_audit_events_direct(&sources_setup_audit_events_audit, SOURCES_SETUP_VIEWED,
                                                  event, sizeof *event));
    CHECK_EQ_MEM(test, &sources_setup_audit_events_audit_before, sizeof sources_setup_audit_events_audit_before,
                 &sources_setup_audit_events_audit, sizeof sources_setup_audit_events_audit);
    return true;
}

static bool sources_setup_audit_events_config_rejected(ctest_t *test, uint16_t kind,
                                                       const void *payload, uint32_t len) {
    sources_setup_config_book before;
    memcpy(&before, &sources_setup_audit_events_config, sizeof before);
    CHECK(test, sources_setup_audit_events_direct(&sources_setup_audit_events_config, kind, payload, len));
    CHECK_EQ_MEM(test, &before, sizeof before, &sources_setup_audit_events_config,
                 sizeof sources_setup_audit_events_config);
    return true;
}

static void sources_setup_audit_events_people_added_reject(ctest_t *test, const people_added *event,
                                                           uint32_t tail_bytes) {
    memset(sources_setup_audit_events_buf, 0, sizeof sources_setup_audit_events_buf);
    memcpy(sources_setup_audit_events_buf, event, sizeof *event);
    for (uint32_t index = 0; index < tail_bytes; index++) sources_setup_audit_events_buf[sizeof *event + index] = 'a';
    CHECK(test, sources_setup_audit_events_roles_rejected(test, INBOX_FOREIGN_PEOPLE_ADDED,
                                                          sources_setup_audit_events_buf, sizeof *event + tail_bytes));
}

static void sources_setup_audit_events_t_people_added_person_zero_rejected(ctest_t *test) {
    people_added event = {.person = 0U};
    sources_setup_audit_events_reset();
    sources_setup_audit_events_people_added_reject(test, &event, 0U);
}

static void sources_setup_audit_events_t_people_added_person_above_cap_rejected(ctest_t *test) {
    people_added event = {.person = 129U};
    sources_setup_audit_events_reset();
    sources_setup_audit_events_people_added_reject(test, &event, 0U);
}

static void sources_setup_audit_events_t_people_added_name_above_max_rejected(ctest_t *test) {
    people_added event = {.person = 1U, .name_bytes = 65U};
    sources_setup_audit_events_reset();
    sources_setup_audit_events_people_added_reject(test, &event, 65U);
}

static void sources_setup_audit_events_t_people_added_email_above_max_rejected(ctest_t *test) {
    people_added event = {.person = 1U, .email_bytes = 65U};
    sources_setup_audit_events_reset();
    sources_setup_audit_events_people_added_reject(test, &event, 65U);
}

static void sources_setup_audit_events_t_people_added_tail_mismatch_rejected(ctest_t *test) {
    people_added event = {.person = 1U, .name_bytes = 2U};
    sources_setup_audit_events_reset();
    sources_setup_audit_events_people_added_reject(test, &event, 1U);
}

static void sources_setup_audit_events_t_people_named_rejected(ctest_t *test) {
    people_named event = {.person = 1U, .name_bytes = 2U};
    sources_setup_audit_events_reset();
    memset(sources_setup_audit_events_buf, 0, sizeof sources_setup_audit_events_buf);
    event.person = 0U;
    memcpy(sources_setup_audit_events_buf, &event, sizeof event);
    CHECK(test, sources_setup_audit_events_roles_rejected(test, INBOX_FOREIGN_PEOPLE_NAMED,
                                                          sources_setup_audit_events_buf, sizeof event));
    event = (people_named){.person = 129U, .name_bytes = 0U};
    memcpy(sources_setup_audit_events_buf, &event, sizeof event);
    CHECK(test, sources_setup_audit_events_roles_rejected(test, INBOX_FOREIGN_PEOPLE_NAMED,
                                                          sources_setup_audit_events_buf, sizeof event));
    event = (people_named){.person = 1U, .name_bytes = 65U};
    memcpy(sources_setup_audit_events_buf, &event, sizeof event);
    memset(sources_setup_audit_events_buf + sizeof event, 'a', 65U);
    CHECK(test, sources_setup_audit_events_roles_rejected(test, INBOX_FOREIGN_PEOPLE_NAMED,
                                                          sources_setup_audit_events_buf, sizeof event + 65U));
    event = (people_named){.person = 1U, .name_bytes = 2U};
    memcpy(sources_setup_audit_events_buf, &event, sizeof event);
    CHECK(test, sources_setup_audit_events_roles_rejected(test, INBOX_FOREIGN_PEOPLE_NAMED,
                                                          sources_setup_audit_events_buf, sizeof event + 1U));
}

static void sources_setup_audit_events_t_people_email_set_rejected(ctest_t *test) {
    people_email_set event = {.person = 0U, .email_bytes = 2U};
    sources_setup_audit_events_reset();
    memcpy(sources_setup_audit_events_buf, &event, sizeof event);
    CHECK(test, sources_setup_audit_events_roles_rejected(test, INBOX_FOREIGN_PEOPLE_EMAIL_SET,
                                                          sources_setup_audit_events_buf, sizeof event));
    event.person = 129U;
    memcpy(sources_setup_audit_events_buf, &event, sizeof event);
    CHECK(test, sources_setup_audit_events_roles_rejected(test, INBOX_FOREIGN_PEOPLE_EMAIL_SET,
                                                          sources_setup_audit_events_buf, sizeof event));
    event = (people_email_set){.person = 1U, .email_bytes = 65U};
    memcpy(sources_setup_audit_events_buf, &event, sizeof event);
    memset(sources_setup_audit_events_buf + sizeof event, 'a', 65U);
    CHECK(test, sources_setup_audit_events_roles_rejected(test, INBOX_FOREIGN_PEOPLE_EMAIL_SET,
                                                          sources_setup_audit_events_buf, sizeof event + 65U));
    event = (people_email_set){.person = 1U, .email_bytes = 2U};
    memcpy(sources_setup_audit_events_buf, &event, sizeof event);
    CHECK(test, sources_setup_audit_events_roles_rejected(test, INBOX_FOREIGN_PEOPLE_EMAIL_SET,
                                                          sources_setup_audit_events_buf, sizeof event + 1U));
}

static void sources_setup_audit_events_t_people_removed_rejected(ctest_t *test) {
    people_removed event = {.person = 0U};
    sources_setup_audit_events_reset();
    memcpy(sources_setup_audit_events_buf, &event, sizeof event);
    CHECK(test, sources_setup_audit_events_roles_rejected(test, INBOX_FOREIGN_PEOPLE_REMOVED,
                                                          sources_setup_audit_events_buf, sizeof event));
    event.person = 129U;
    memcpy(sources_setup_audit_events_buf, &event, sizeof event);
    CHECK(test, sources_setup_audit_events_roles_rejected(test, INBOX_FOREIGN_PEOPLE_REMOVED,
                                                          sources_setup_audit_events_buf, sizeof event));
}

static void sources_setup_audit_events_owners_reject(ctest_t *test, const people_owners_seeded *event,
                                                     const char *tail, uint32_t tail_bytes) {
    memset(sources_setup_audit_events_buf, 0, sizeof sources_setup_audit_events_buf);
    memcpy(sources_setup_audit_events_buf, event, sizeof *event);
    if (tail_bytes > 0U) memcpy(sources_setup_audit_events_buf + sizeof *event, tail, tail_bytes);
    CHECK(test, sources_setup_audit_events_roles_rejected(test, INBOX_FOREIGN_PEOPLE_OWNERS_SEEDED,
                                                          sources_setup_audit_events_buf, sizeof *event + tail_bytes));
}

static void sources_setup_audit_events_t_owners_seeded_rejected(ctest_t *test) {
    people_owners_seeded event;
    static const char emails[] =
        "0123456789012345678901234567890123456789012345678901234567890123456789";
    sources_setup_audit_events_reset();
    event = (people_owners_seeded){.count = 5U};
    sources_setup_audit_events_owners_reject(test, &event, NULL, 0U);
    event = (people_owners_seeded){.count = 0U, .reserved = {1U, 0U, 0U}};
    sources_setup_audit_events_owners_reject(test, &event, NULL, 0U);
    event = (people_owners_seeded){.count = 1U, .email_1_bytes = 2U};
    sources_setup_audit_events_owners_reject(test, &event, emails, 2U);
    event = (people_owners_seeded){.count = 1U, .email_1_bytes = 65U};
    sources_setup_audit_events_owners_reject(test, &event, emails, 65U);
    event = (people_owners_seeded){.count = 1U, .email_1_bytes = 3U, .email_2_bytes = 1U};
    sources_setup_audit_events_owners_reject(test, &event, emails, 4U);
    event = (people_owners_seeded){.count = 1U, .email_1_bytes = 3U};
    sources_setup_audit_events_owners_reject(test, &event, emails, 2U);
}

static void sources_setup_audit_events_t_stale_owners_ignored(ctest_t *test) {
    people_owners_seeded event;
    static const char old_email[] = "old@example.invalid";
    static const char new_email[] = "new@example.invalid";
    sources_setup_audit_events_reset();
    event = (people_owners_seeded){.count = 1U, .email_1_bytes = 19U};
    memcpy(sources_setup_audit_events_buf, &event, sizeof event);
    memcpy(sources_setup_audit_events_buf + sizeof event, old_email, 19U);
    CHECK(test, sources_setup_audit_events_direct(&sources_setup_audit_events_roles,
                                                  INBOX_FOREIGN_PEOPLE_OWNERS_SEEDED,
                                                  sources_setup_audit_events_buf, sizeof event + 19U));
    CHECK_EQ_U64(test, sources_setup_audit_events_roles.owners_held, 1U);
    memcpy(&sources_setup_audit_events_roles_before, &sources_setup_audit_events_roles,
           sizeof sources_setup_audit_events_roles_before);
    memcpy(sources_setup_audit_events_buf + sizeof event, new_email, 19U);
    sources_setup_audit_events_seq -= 1U;
    CHECK(test, sources_setup_audit_events_direct(&sources_setup_audit_events_roles,
                                                  INBOX_FOREIGN_PEOPLE_OWNERS_SEEDED,
                                                  sources_setup_audit_events_buf, sizeof event + 19U));
    CHECK_EQ_MEM(test, &sources_setup_audit_events_roles_before, sizeof sources_setup_audit_events_roles_before,
                 &sources_setup_audit_events_roles, sizeof sources_setup_audit_events_roles);
}

static void sources_setup_audit_events_t_stale_person_changes_ignored(ctest_t *test) {
    people_added added = {.person = 1U, .name_bytes = 3U, .email_bytes = 5U};
    people_named named = {.person = 1U, .name_bytes = 3U};
    people_email_set email = {.person = 1U, .email_bytes = 5U};
    people_removed removed = {.person = 1U};
    sources_setup_audit_events_reset();
    memcpy(sources_setup_audit_events_buf, &added, sizeof added);
    memcpy(sources_setup_audit_events_buf + sizeof added, "old", 3U);
    memcpy(sources_setup_audit_events_buf + sizeof added + 3U, "abcde", 5U);
    CHECK(test, sources_setup_audit_events_direct(&sources_setup_audit_events_roles, INBOX_FOREIGN_PEOPLE_ADDED,
                                                  sources_setup_audit_events_buf, sizeof added + 8U));
    memcpy(&sources_setup_audit_events_roles_before, &sources_setup_audit_events_roles,
           sizeof sources_setup_audit_events_roles_before);
    sources_setup_audit_events_seq -= 1U;
    memcpy(sources_setup_audit_events_buf, &named, sizeof named);
    memcpy(sources_setup_audit_events_buf + sizeof named, "new", 3U);
    CHECK(test, sources_setup_audit_events_direct(&sources_setup_audit_events_roles, INBOX_FOREIGN_PEOPLE_NAMED,
                                                  sources_setup_audit_events_buf, sizeof named + 3U));
    memcpy(sources_setup_audit_events_buf, &email, sizeof email);
    memcpy(sources_setup_audit_events_buf + sizeof email, "newem", 5U);
    CHECK(test, sources_setup_audit_events_direct(&sources_setup_audit_events_roles, INBOX_FOREIGN_PEOPLE_EMAIL_SET,
                                                  sources_setup_audit_events_buf, sizeof email + 5U));
    memcpy(sources_setup_audit_events_buf, &removed, sizeof removed);
    CHECK(test, sources_setup_audit_events_direct(&sources_setup_audit_events_roles, INBOX_FOREIGN_PEOPLE_REMOVED,
                                                  sources_setup_audit_events_buf, sizeof removed));
    CHECK_EQ_MEM(test, &sources_setup_audit_events_roles_before, sizeof sources_setup_audit_events_roles_before,
                 &sources_setup_audit_events_roles, sizeof sources_setup_audit_events_roles);
}

static void sources_setup_audit_events_t_audit_viewed_invalid_rejected(ctest_t *test) {
    sources_setup_viewed event = {.outcome = 0U, .action = 1U, .caller = 1U};
    sources_setup_audit_events_reset();
    CHECK(test, sources_setup_audit_events_audit_rejected(test, &event));
    event = (sources_setup_viewed){.outcome = 5U, .action = 1U, .caller = 1U};
    CHECK(test, sources_setup_audit_events_audit_rejected(test, &event));
    event = (sources_setup_viewed){.outcome = 1U, .action = 5U, .caller = 1U};
    CHECK(test, sources_setup_audit_events_audit_rejected(test, &event));
    event = (sources_setup_viewed){.outcome = 1U, .action = 1U, .caller = 0U};
    CHECK(test, sources_setup_audit_events_audit_rejected(test, &event));
    event = (sources_setup_viewed){.outcome = 1U, .action = 1U, .caller = 6U};
    CHECK(test, sources_setup_audit_events_audit_rejected(test, &event));
    event = (sources_setup_viewed){.outcome = 1U, .action = 1U, .caller = 1U};
    event.reserved[0] = 1U;
    CHECK(test, sources_setup_audit_events_audit_rejected(test, &event));
}

static void sources_setup_audit_events_t_audit_viewed_workers_kept(ctest_t *test) {
    sources_setup_viewed event = {.outcome = 1U, .action = 1U, .caller = 4U};
    sources_setup_audit_events_reset();
    CHECK(test, sources_setup_audit_events_direct(&sources_setup_audit_events_audit, SOURCES_SETUP_VIEWED, &event,
                                                  sizeof event));
    event.caller = 5U;
    CHECK(test, sources_setup_audit_events_direct(&sources_setup_audit_events_audit, SOURCES_SETUP_VIEWED, &event,
                                                  sizeof event));
    CHECK_EQ_U64(test, sources_setup_audit_held(&sources_setup_audit_events_audit, false), 2U);
}

static void sources_setup_audit_events_t_config_enabled_invalid_ignored(ctest_t *test) {
    sources_source_enabled_set event = {.channel = 1U, .enabled = 0U};
    sources_setup_audit_events_reset();
    CHECK(test, sources_setup_audit_events_direct(&sources_setup_audit_events_config,
                                                  SOURCES_SOURCE_ENABLED_SET, &event, sizeof event));
    CHECK(test, !sources_setup_source_enabled(&sources_setup_audit_events_config, 1U));
    event.enabled = 2U;
    CHECK(test, sources_setup_audit_events_config_rejected(test, SOURCES_SOURCE_ENABLED_SET, &event, sizeof event));
    event = (sources_source_enabled_set){.channel = 1U, .enabled = 1U};
    event.reserved[0] = 1U;
    CHECK(test, sources_setup_audit_events_config_rejected(test, SOURCES_SOURCE_ENABLED_SET, &event, sizeof event));
    event = (sources_source_enabled_set){.channel = 0U, .enabled = 1U};
    CHECK(test, sources_setup_audit_events_config_rejected(test, SOURCES_SOURCE_ENABLED_SET, &event, sizeof event));
    event = (sources_source_enabled_set){.channel = 8U, .enabled = 1U};
    CHECK(test, sources_setup_audit_events_config_rejected(test, SOURCES_SOURCE_ENABLED_SET, &event, sizeof event));
}

static void sources_setup_audit_events_t_config_submit_invalid_ignored(ctest_t *test) {
    sources_submit_settings event;
    sources_setup_audit_events_reset();
    memset(&event, 0, sizeof event);
    event.worker_count = 2U;
    memset(event.workers, 0x11, SOURCES_HASH_BYTES);
    memset(event.workers + SOURCES_HASH_BYTES, 0x22, SOURCES_HASH_BYTES);
    CHECK(test, sources_setup_audit_events_direct(&sources_setup_audit_events_config, SOURCES_SUBMIT_SETTINGS,
                                                  &event, sizeof event));
    CHECK_EQ_U64(test, sources_setup_audit_events_config.saved_worker_count, 2U);
    event.worker_count = 0U;
    memset(event.workers, 0x33, SOURCES_HASH_BYTES);
    CHECK(test, sources_setup_audit_events_config_rejected(test, SOURCES_SUBMIT_SETTINGS, &event, sizeof event));
    event.worker_count = 5U;
    CHECK(test, sources_setup_audit_events_config_rejected(test, SOURCES_SUBMIT_SETTINGS, &event, sizeof event));
}

CTEST_SUITE("sources_setup_audit_events",
            {"people_added_person_zero_rejected", sources_setup_audit_events_t_people_added_person_zero_rejected},
            {"people_added_person_above_cap_rejected",
             sources_setup_audit_events_t_people_added_person_above_cap_rejected},
            {"people_added_name_above_max_rejected",
             sources_setup_audit_events_t_people_added_name_above_max_rejected},
            {"people_added_email_above_max_rejected",
             sources_setup_audit_events_t_people_added_email_above_max_rejected},
            {"people_added_tail_mismatch_rejected",
             sources_setup_audit_events_t_people_added_tail_mismatch_rejected},
            {"people_named_rejected", sources_setup_audit_events_t_people_named_rejected},
            {"people_email_set_rejected", sources_setup_audit_events_t_people_email_set_rejected},
            {"people_removed_rejected", sources_setup_audit_events_t_people_removed_rejected},
            {"owners_seeded_rejected", sources_setup_audit_events_t_owners_seeded_rejected},
            {"stale_owners_ignored", sources_setup_audit_events_t_stale_owners_ignored},
            {"stale_person_changes_ignored", sources_setup_audit_events_t_stale_person_changes_ignored},
            {"audit_viewed_invalid_rejected", sources_setup_audit_events_t_audit_viewed_invalid_rejected},
            {"audit_viewed_workers_kept", sources_setup_audit_events_t_audit_viewed_workers_kept},
            {"config_enabled_invalid_ignored", sources_setup_audit_events_t_config_enabled_invalid_ignored},
            {"config_submit_invalid_ignored", sources_setup_audit_events_t_config_submit_invalid_ignored})
