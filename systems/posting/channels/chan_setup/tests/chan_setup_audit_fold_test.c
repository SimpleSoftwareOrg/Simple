#include <stdint.h>
#include <string.h>

#include "ctest/ctest.h"
#include "systems/posting/channels/chan_setup/tests/chan_setup_audit_kit.h"

static chan_setup_state chan_setup_audit_fold_state;
static unsigned char chan_setup_audit_fold_buf[512];

static void chan_setup_audit_fold_reset(void) {
    memset(&chan_setup_audit_fold_state, 0, sizeof chan_setup_audit_fold_state);
    memset(chan_setup_audit_fold_buf, 0, sizeof chan_setup_audit_fold_buf);
}

static bool chan_setup_audit_fold_event(uint16_t kind, const void *payload, uint32_t len, uint64_t source_seq) {
    ev_head head = {0};
    head.kind = kind;
    head.len = len;
    head.cause = source_seq;
    return chan_setup_fold(&chan_setup_audit_fold_state, &head, payload);
}

static bool chan_setup_audit_fold_add_person(uint32_t person, const char *name, const char *email,
                                             uint64_t source_seq) {
    people_added event = {0};
    size_t name_len = name == NULL ? 0u : strlen(name);
    size_t email_len = email == NULL ? 0u : strlen(email);
    event.person = person;
    event.name_bytes = (uint16_t)name_len;
    event.email_bytes = (uint16_t)email_len;
    memcpy(chan_setup_audit_fold_buf, &event, sizeof event);
    if (name_len > 0u) memcpy(chan_setup_audit_fold_buf + sizeof event, name, name_len);
    if (email_len > 0u) memcpy(chan_setup_audit_fold_buf + sizeof event + name_len, email, email_len);
    return chan_setup_audit_fold_event(POSTING_FOREIGN_PEOPLE_ADDED, chan_setup_audit_fold_buf,
                                       (uint32_t)(sizeof event + name_len + email_len), source_seq);
}

static bool chan_setup_audit_fold_email_set(uint32_t person, const char *email, uint64_t source_seq) {
    people_email_set event = {0};
    size_t email_len = email == NULL ? 0u : strlen(email);
    event.person = person;
    event.email_bytes = (uint16_t)email_len;
    memcpy(chan_setup_audit_fold_buf, &event, sizeof event);
    if (email_len > 0u) memcpy(chan_setup_audit_fold_buf + sizeof event, email, email_len);
    return chan_setup_audit_fold_event(POSTING_FOREIGN_PEOPLE_EMAIL_SET, chan_setup_audit_fold_buf,
                                       (uint32_t)(sizeof event + email_len), source_seq);
}

static bool chan_setup_audit_fold_seed_one(const char *email, uint64_t source_seq) {
    people_owners_seeded event = {0};
    size_t email_len = strlen(email);
    event.count = 1u;
    event.email_1_bytes = (uint8_t)email_len;
    memcpy(chan_setup_audit_fold_buf, &event, sizeof event);
    memcpy(chan_setup_audit_fold_buf + sizeof event, email, email_len);
    return chan_setup_audit_fold_event(POSTING_FOREIGN_PEOPLE_OWNERS_SEEDED, chan_setup_audit_fold_buf,
                                       (uint32_t)(sizeof event + email_len), source_seq);
}

static bool chan_setup_audit_fold_owners(const people_owners_seeded *event, uint32_t tail_len, uint64_t source_seq) {
    memcpy(chan_setup_audit_fold_buf, event, sizeof *event);
    if (tail_len > 0u) memset(chan_setup_audit_fold_buf + sizeof *event, 0, tail_len);
    return chan_setup_audit_fold_event(POSTING_FOREIGN_PEOPLE_OWNERS_SEEDED, chan_setup_audit_fold_buf,
                                       (uint32_t)(sizeof *event + tail_len), source_seq);
}

static void t_chan_setup_audit_fold_unknown_kind_dropped(ctest_t *test) {
    unsigned char payload[8] = {0};
    chan_setup_audit_fold_reset();
    CHECK(test, !chan_setup_audit_fold_event(12345u, payload, sizeof payload, 100));
    CHECK_EQ_U64(test, chan_setup_unapplied_count(&chan_setup_audit_fold_state), 1u);
    CHECK_EQ_U64(test, chan_setup_owner_count(&chan_setup_audit_fold_state), 0u);
    CHECK_EQ_U64(test, chan_setup_audit_total(&chan_setup_audit_fold_state), 0u);
}

static void t_chan_setup_audit_fold_people_added_short_length_dropped(ctest_t *test) {
    people_added event = {.person = 1u};
    chan_setup_audit_fold_reset();
    memcpy(chan_setup_audit_fold_buf, &event, sizeof event);
    CHECK(test, !chan_setup_audit_fold_event(POSTING_FOREIGN_PEOPLE_ADDED, chan_setup_audit_fold_buf,
                                             (uint32_t)(sizeof event - 1u), 100));
    CHECK_EQ_U64(test, chan_setup_unapplied_count(&chan_setup_audit_fold_state), 1u);
}

static void t_chan_setup_audit_fold_people_added_invalid_person_dropped(ctest_t *test) {
    static const uint32_t persons[] = {0u, 129u};
    size_t index;
    chan_setup_audit_fold_reset();
    for (index = 0u; index < sizeof persons / sizeof persons[0]; index++) {
        unsigned char payload[16] = {0};
        people_added event = {.person = persons[index]};
        memcpy(payload, &event, sizeof event);
        CHECK(test, chan_setup_audit_fold_event(POSTING_FOREIGN_PEOPLE_ADDED, payload, sizeof event, 100));
        CHECK_EQ_U64(test, chan_setup_unapplied_count(&chan_setup_audit_fold_state), index + 1u);
    }
    CHECK_EQ_U64(test, chan_setup_audit_fold_state.people[0].active, 0u);
}

static void t_chan_setup_audit_fold_people_added_tail_mismatch_dropped(ctest_t *test) {
    people_added event = {.person = 1u, .name_bytes = 2u, .email_bytes = 3u};
    chan_setup_audit_fold_reset();
    memcpy(chan_setup_audit_fold_buf, &event, sizeof event);
    CHECK(test, chan_setup_audit_fold_event(POSTING_FOREIGN_PEOPLE_ADDED, chan_setup_audit_fold_buf,
                                            (uint32_t)(sizeof event + 4u), 100));
    CHECK_EQ_U64(test, chan_setup_unapplied_count(&chan_setup_audit_fold_state), 1u);
    CHECK_EQ_U64(test, chan_setup_audit_fold_state.people[0].active, 0u);
}

static void t_chan_setup_audit_fold_people_added_email_too_long_dropped(ctest_t *test) {
    char email[66];
    memset(email, 'a', 65u);
    email[65] = '\0';
    chan_setup_audit_fold_reset();
    CHECK(test, chan_setup_audit_fold_add_person(1u, NULL, email, 100));
    CHECK_EQ_U64(test, chan_setup_unapplied_count(&chan_setup_audit_fold_state), 1u);
    CHECK_EQ_U64(test, chan_setup_audit_fold_state.people[0].active, 0u);
}

static void t_chan_setup_audit_fold_people_added_older_email_ignored(ctest_t *test) {
    chan_setup_audit_fold_reset();
    CHECK(test, chan_setup_audit_fold_add_person(1u, "Owner", "old@venue-example.test", 100));
    CHECK(test, chan_setup_audit_fold_add_person(1u, "Owner", "new@venue-example.test", 50));
    CHECK_EQ_U64(test, chan_setup_unapplied_count(&chan_setup_audit_fold_state), 0u);
    CHECK_EQ_MEM(test, chan_setup_audit_fold_state.people[0].email, 22u, "old@venue-example.test", 22u);
}

static void t_chan_setup_audit_fold_people_email_set_invalid_person_dropped(ctest_t *test) {
    static const uint32_t persons[] = {0u, 129u};
    size_t index;
    chan_setup_audit_fold_reset();
    for (index = 0u; index < sizeof persons / sizeof persons[0]; index++) {
        CHECK(test, chan_setup_audit_fold_email_set(persons[index], NULL, 100));
        CHECK_EQ_U64(test, chan_setup_unapplied_count(&chan_setup_audit_fold_state), index + 1u);
    }
}

static void t_chan_setup_audit_fold_people_email_set_tail_mismatch_dropped(ctest_t *test) {
    people_email_set event = {.person = 1u, .email_bytes = 3u};
    chan_setup_audit_fold_reset();
    memcpy(chan_setup_audit_fold_buf, &event, sizeof event);
    CHECK(test, chan_setup_audit_fold_event(POSTING_FOREIGN_PEOPLE_EMAIL_SET, chan_setup_audit_fold_buf,
                                            sizeof event, 100));
    CHECK_EQ_U64(test, chan_setup_unapplied_count(&chan_setup_audit_fold_state), 1u);
}

static void t_chan_setup_audit_fold_people_email_set_too_long_dropped(ctest_t *test) {
    char email[66];
    memset(email, 'b', 65u);
    email[65] = '\0';
    chan_setup_audit_fold_reset();
    CHECK(test, chan_setup_audit_fold_email_set(1u, email, 100));
    CHECK_EQ_U64(test, chan_setup_unapplied_count(&chan_setup_audit_fold_state), 1u);
}

static void t_chan_setup_audit_fold_people_removed_invalid_person_dropped(ctest_t *test) {
    static const uint32_t persons[] = {0u, 129u};
    size_t index;
    chan_setup_audit_fold_reset();
    for (index = 0u; index < sizeof persons / sizeof persons[0]; index++) {
        people_removed event = {.person = persons[index]};
        CHECK(test, chan_setup_audit_fold_event(POSTING_FOREIGN_PEOPLE_REMOVED, &event, sizeof event, 100));
        CHECK_EQ_U64(test, chan_setup_unapplied_count(&chan_setup_audit_fold_state), index + 1u);
    }
}

static void t_chan_setup_audit_fold_people_removed_wrong_length_dropped(ctest_t *test) {
    people_removed event = {.person = 1u};
    chan_setup_audit_fold_reset();
    memcpy(chan_setup_audit_fold_buf, &event, sizeof event);
    CHECK(test, !chan_setup_audit_fold_event(POSTING_FOREIGN_PEOPLE_REMOVED, chan_setup_audit_fold_buf,
                                             (uint32_t)(sizeof event - 1u), 100));
    CHECK_EQ_U64(test, chan_setup_unapplied_count(&chan_setup_audit_fold_state), 1u);
}

static void t_chan_setup_audit_fold_people_removed_older_ignored(ctest_t *test) {
    people_removed event = {.person = 1u};
    chan_setup_audit_fold_reset();
    CHECK(test, chan_setup_audit_fold_add_person(1u, "Owner", "owner@venue-example.test", 100));
    CHECK(test, chan_setup_audit_fold_event(POSTING_FOREIGN_PEOPLE_REMOVED, &event, sizeof event, 50));
    CHECK_EQ_U64(test, chan_setup_audit_fold_state.people[0].active, 1u);
    CHECK_EQ_U64(test, chan_setup_unapplied_count(&chan_setup_audit_fold_state), 0u);
}

static void t_chan_setup_audit_fold_owners_seeded_invalid_count_dropped(ctest_t *test) {
    people_owners_seeded event = {.count = 5u};
    chan_setup_audit_fold_reset();
    CHECK(test, chan_setup_audit_fold_owners(&event, 0u, 100));
    CHECK_EQ_U64(test, chan_setup_unapplied_count(&chan_setup_audit_fold_state), 1u);
    CHECK_EQ_U64(test, chan_setup_owner_count(&chan_setup_audit_fold_state), 0u);
}

static void t_chan_setup_audit_fold_owners_seeded_reserved_nonzero_dropped(ctest_t *test) {
    people_owners_seeded event = {.count = 1u, .email_1_bytes = 5u};
    event.reserved[0] = 1u;
    chan_setup_audit_fold_reset();
    CHECK(test, chan_setup_audit_fold_owners(&event, 5u, 100));
    CHECK_EQ_U64(test, chan_setup_unapplied_count(&chan_setup_audit_fold_state), 1u);
    CHECK_EQ_U64(test, chan_setup_owner_count(&chan_setup_audit_fold_state), 0u);
}

static void t_chan_setup_audit_fold_owners_seeded_invalid_lengths_dropped(ctest_t *test) {
    static const people_owners_seeded cases[] = {
        {.count = 1u, .email_1_bytes = 2u},
        {.count = 1u, .email_1_bytes = 65u},
        {.count = 1u, .email_1_bytes = 5u, .email_2_bytes = 1u},
        {.count = 1u, .email_1_bytes = 5u}
    };
    static const uint32_t tail_lens[] = {2u, 65u, 6u, 4u};
    size_t index;
    chan_setup_audit_fold_reset();
    for (index = 0u; index < sizeof cases / sizeof cases[0]; index++) {
        CHECK(test, chan_setup_audit_fold_owners(&cases[index], tail_lens[index], 100));
        CHECK_EQ_U64(test, chan_setup_unapplied_count(&chan_setup_audit_fold_state), index + 1u);
    }
    CHECK_EQ_U64(test, chan_setup_owner_count(&chan_setup_audit_fold_state), 0u);
}

static void t_chan_setup_audit_fold_owners_seeded_older_ignored(ctest_t *test) {
    chan_setup_audit_fold_reset();
    CHECK(test, chan_setup_audit_fold_seed_one("owner@venue-example.test", 200));
    CHECK(test, chan_setup_audit_fold_seed_one("other@venue-example.test", 100));
    CHECK_EQ_U64(test, chan_setup_unapplied_count(&chan_setup_audit_fold_state), 0u);
    CHECK_EQ_U64(test, chan_setup_owner_count(&chan_setup_audit_fold_state), 1u);
    CHECK_EQ_MEM(test, chan_setup_audit_fold_state.owner_emails, 24u, "owner@venue-example.test", 24u);
}

CTEST_SUITE("chan_setup_audit_fold",
            {"fold_unknown_kind_dropped", t_chan_setup_audit_fold_unknown_kind_dropped},
            {"fold_people_added_short_length_dropped",
             t_chan_setup_audit_fold_people_added_short_length_dropped},
            {"fold_people_added_invalid_person_dropped",
             t_chan_setup_audit_fold_people_added_invalid_person_dropped},
            {"fold_people_added_tail_mismatch_dropped",
             t_chan_setup_audit_fold_people_added_tail_mismatch_dropped},
            {"fold_people_added_email_too_long_dropped",
             t_chan_setup_audit_fold_people_added_email_too_long_dropped},
            {"fold_people_added_older_email_ignored",
             t_chan_setup_audit_fold_people_added_older_email_ignored},
            {"fold_people_email_set_invalid_person_dropped",
             t_chan_setup_audit_fold_people_email_set_invalid_person_dropped},
            {"fold_people_email_set_tail_mismatch_dropped",
             t_chan_setup_audit_fold_people_email_set_tail_mismatch_dropped},
            {"fold_people_email_set_too_long_dropped",
             t_chan_setup_audit_fold_people_email_set_too_long_dropped},
            {"fold_people_removed_invalid_person_dropped",
             t_chan_setup_audit_fold_people_removed_invalid_person_dropped},
            {"fold_people_removed_wrong_length_dropped",
             t_chan_setup_audit_fold_people_removed_wrong_length_dropped},
            {"fold_people_removed_older_ignored", t_chan_setup_audit_fold_people_removed_older_ignored},
            {"fold_owners_seeded_invalid_count_dropped",
             t_chan_setup_audit_fold_owners_seeded_invalid_count_dropped},
            {"fold_owners_seeded_reserved_nonzero_dropped",
             t_chan_setup_audit_fold_owners_seeded_reserved_nonzero_dropped},
            {"fold_owners_seeded_invalid_lengths_dropped",
             t_chan_setup_audit_fold_owners_seeded_invalid_lengths_dropped},
            {"fold_owners_seeded_older_ignored", t_chan_setup_audit_fold_owners_seeded_older_ignored})
