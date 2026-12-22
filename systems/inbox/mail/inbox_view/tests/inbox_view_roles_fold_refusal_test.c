#include <string.h>

#include "ctest/ctest.h"
#include "systems/inbox/mail/inbox_view/tests/inbox_view_bench.h"

enum {
    INBOX_VIEW_ROLES_FOLD_TAIL_MAX = 512,
    INBOX_VIEW_ROLES_FOLD_LONG_BYTES = 65
};

static inbox_view_bench inbox_view_roles_fold_b;
static unsigned char inbox_view_roles_fold_tail[INBOX_VIEW_ROLES_FOLD_TAIL_MAX];
static char inbox_view_roles_fold_text[INBOX_VIEW_ROLES_FOLD_LONG_BYTES];

static evtest_rc inbox_view_roles_fold_stored(uint16_t kind, const void *payload, uint32_t len) {
    evtest_event event = {.kind = kind, .len = len, .payload = payload,
                          .time_us = inbox_view_roles_fold_b.time_us, .stored = true};
    return evtest_kit_fold(&inbox_view_roles_fold_b.kit, &event);
}

static evtest_rc inbox_view_roles_fold_added(uint32_t person, uint16_t name_bytes, uint16_t email_bytes,
                                             const char *tail) {
    people_added event = {.person = person, .name_bytes = name_bytes, .email_bytes = email_bytes};
    uint32_t tail_bytes = name_bytes;
    tail_bytes += email_bytes;
    if (tail_bytes > INBOX_VIEW_ROLES_FOLD_TAIL_MAX - PEOPLE_ADDED_BYTES) return EVTEST_ARG;
    memcpy(inbox_view_roles_fold_tail, &event, sizeof event);
    if (tail_bytes > 0U) memcpy(inbox_view_roles_fold_tail + PEOPLE_ADDED_BYTES, tail, tail_bytes);
    return inbox_view_roles_fold_stored(INBOX_FOREIGN_PEOPLE_ADDED, inbox_view_roles_fold_tail,
                                        PEOPLE_ADDED_BYTES + tail_bytes);
}

static evtest_rc inbox_view_roles_fold_named(uint32_t person, uint16_t name_bytes, const char *tail) {
    people_named event = {.person = person, .name_bytes = name_bytes, .reserved = 0};
    uint32_t tail_bytes = name_bytes;
    if (tail_bytes > INBOX_VIEW_ROLES_FOLD_TAIL_MAX - PEOPLE_NAMED_BYTES) return EVTEST_ARG;
    memcpy(inbox_view_roles_fold_tail, &event, sizeof event);
    if (tail_bytes > 0U) memcpy(inbox_view_roles_fold_tail + PEOPLE_NAMED_BYTES, tail, tail_bytes);
    return inbox_view_roles_fold_stored(INBOX_FOREIGN_PEOPLE_NAMED, inbox_view_roles_fold_tail,
                                        PEOPLE_NAMED_BYTES + tail_bytes);
}

static evtest_rc inbox_view_roles_fold_email_set(uint32_t person, uint16_t email_bytes, const char *tail) {
    people_email_set event = {.person = person, .email_bytes = email_bytes, .reserved = 0};
    uint32_t tail_bytes = email_bytes;
    if (tail_bytes > INBOX_VIEW_ROLES_FOLD_TAIL_MAX - PEOPLE_EMAIL_SET_BYTES) return EVTEST_ARG;
    memcpy(inbox_view_roles_fold_tail, &event, sizeof event);
    if (tail_bytes > 0U) memcpy(inbox_view_roles_fold_tail + PEOPLE_EMAIL_SET_BYTES, tail, tail_bytes);
    return inbox_view_roles_fold_stored(INBOX_FOREIGN_PEOPLE_EMAIL_SET, inbox_view_roles_fold_tail,
                                        PEOPLE_EMAIL_SET_BYTES + tail_bytes);
}

static void inbox_view_roles_expect_empty(ctest_t *test, const inbox_view_roles_book *roles) {
    CHECK_EQ_U64(test, roles->unapplied, 1);
    CHECK_EQ_U64(test, roles->people[0].number, 0);
    CHECK_EQ_U64(test, roles->people[0].held, 0);
    CHECK_EQ_U64(test, roles->owner_count, 0);
    CHECK_EQ_U64(test, roles->owners_held, 0);
}

static void t_inbox_view_roles_added_person_zero_refused(ctest_t *test) {
    people_added event = {.person = 0, .name_bytes = 0, .email_bytes = 0};
    CHECK(test, inbox_view_bench_open(&inbox_view_roles_fold_b));
    CHECK_EQ_I64(test, inbox_view_roles_fold_stored(INBOX_FOREIGN_PEOPLE_ADDED, &event, PEOPLE_ADDED_BYTES),
                 EVTEST_OK);
    inbox_view_roles_expect_empty(test, inbox_view_bench_roles(&inbox_view_roles_fold_b));
}

static void t_inbox_view_roles_added_person_over_cap_refused(ctest_t *test) {
    people_added event = {.person = 129, .name_bytes = 0, .email_bytes = 0};
    const inbox_view_roles_book *roles;
    CHECK(test, inbox_view_bench_open(&inbox_view_roles_fold_b));
    CHECK_EQ_I64(test, inbox_view_roles_fold_stored(INBOX_FOREIGN_PEOPLE_ADDED, &event, PEOPLE_ADDED_BYTES),
                 EVTEST_OK);
    roles = inbox_view_bench_roles(&inbox_view_roles_fold_b);
    inbox_view_roles_expect_empty(test, roles);
    CHECK_EQ_U64(test, roles->people[127].number, 0);
}

static void t_inbox_view_roles_added_name_too_long_refused(ctest_t *test) {
    CHECK(test, inbox_view_bench_open(&inbox_view_roles_fold_b));
    CHECK_EQ_I64(test, inbox_view_roles_fold_added(1, 65, 0, inbox_view_roles_fold_text), EVTEST_OK);
    inbox_view_roles_expect_empty(test, inbox_view_bench_roles(&inbox_view_roles_fold_b));
}

static void t_inbox_view_roles_added_email_too_long_refused(ctest_t *test) {
    CHECK(test, inbox_view_bench_open(&inbox_view_roles_fold_b));
    CHECK_EQ_I64(test, inbox_view_roles_fold_added(1, 0, 65, inbox_view_roles_fold_text), EVTEST_OK);
    inbox_view_roles_expect_empty(test, inbox_view_bench_roles(&inbox_view_roles_fold_b));
}

static void t_inbox_view_roles_added_tail_length_mismatch_catalog_rejects(ctest_t *test) {
    people_added event = {.person = 1, .name_bytes = 1, .email_bytes = 0};
    CHECK(test, inbox_view_bench_open(&inbox_view_roles_fold_b));
    CHECK_EQ_I64(test, inbox_view_roles_fold_stored(INBOX_FOREIGN_PEOPLE_ADDED, &event, PEOPLE_ADDED_BYTES),
                 EVTEST_INVALID);
    CHECK_EQ_U64(test, inbox_view_bench_roles(&inbox_view_roles_fold_b)->unapplied, 0);
    CHECK_EQ_U64(test, inbox_view_bench_roles(&inbox_view_roles_fold_b)->people[0].number, 0);
}

static void t_inbox_view_roles_named_person_zero_refused(ctest_t *test) {
    CHECK(test, inbox_view_bench_open(&inbox_view_roles_fold_b));
    CHECK_EQ_I64(test, inbox_view_roles_fold_stored(INBOX_FOREIGN_PEOPLE_NAMED,
                   &(people_named){.person = 0, .name_bytes = 0, .reserved = 0}, PEOPLE_NAMED_BYTES), EVTEST_OK);
    inbox_view_roles_expect_empty(test, inbox_view_bench_roles(&inbox_view_roles_fold_b));
}

static void t_inbox_view_roles_named_person_over_cap_refused(ctest_t *test) {
    CHECK(test, inbox_view_bench_open(&inbox_view_roles_fold_b));
    CHECK_EQ_I64(test, inbox_view_roles_fold_stored(INBOX_FOREIGN_PEOPLE_NAMED,
                   &(people_named){.person = 129, .name_bytes = 0, .reserved = 0}, PEOPLE_NAMED_BYTES), EVTEST_OK);
    inbox_view_roles_expect_empty(test, inbox_view_bench_roles(&inbox_view_roles_fold_b));
}

static void t_inbox_view_roles_named_tail_length_mismatch_catalog_rejects(ctest_t *test) {
    people_named event = {.person = 1, .name_bytes = 1, .reserved = 0};
    CHECK(test, inbox_view_bench_open(&inbox_view_roles_fold_b));
    CHECK_EQ_I64(test, inbox_view_roles_fold_stored(INBOX_FOREIGN_PEOPLE_NAMED, &event, PEOPLE_NAMED_BYTES),
                 EVTEST_INVALID);
    CHECK_EQ_U64(test, inbox_view_bench_roles(&inbox_view_roles_fold_b)->unapplied, 0);
    CHECK_EQ_U64(test, inbox_view_bench_roles(&inbox_view_roles_fold_b)->people[0].number, 0);
}

static void t_inbox_view_roles_named_name_too_long_catalog_rejects(ctest_t *test) {
    CHECK(test, inbox_view_bench_open(&inbox_view_roles_fold_b));
    CHECK_EQ_I64(test, inbox_view_roles_fold_named(1, 65, inbox_view_roles_fold_text), EVTEST_INVALID);
    CHECK_EQ_U64(test, inbox_view_bench_roles(&inbox_view_roles_fold_b)->unapplied, 0);
    CHECK_EQ_U64(test, inbox_view_bench_roles(&inbox_view_roles_fold_b)->people[0].number, 0);
}

static void t_inbox_view_roles_email_set_person_zero_refused(ctest_t *test) {
    CHECK(test, inbox_view_bench_open(&inbox_view_roles_fold_b));
    CHECK_EQ_I64(test, inbox_view_roles_fold_stored(INBOX_FOREIGN_PEOPLE_EMAIL_SET,
                   &(people_email_set){.person = 0, .email_bytes = 0, .reserved = 0}, PEOPLE_EMAIL_SET_BYTES),
                 EVTEST_OK);
    inbox_view_roles_expect_empty(test, inbox_view_bench_roles(&inbox_view_roles_fold_b));
}

static void t_inbox_view_roles_email_set_person_over_cap_refused(ctest_t *test) {
    CHECK(test, inbox_view_bench_open(&inbox_view_roles_fold_b));
    CHECK_EQ_I64(test, inbox_view_roles_fold_stored(INBOX_FOREIGN_PEOPLE_EMAIL_SET,
                   &(people_email_set){.person = 129, .email_bytes = 0, .reserved = 0}, PEOPLE_EMAIL_SET_BYTES),
                 EVTEST_OK);
    inbox_view_roles_expect_empty(test, inbox_view_bench_roles(&inbox_view_roles_fold_b));
}

static void t_inbox_view_roles_email_set_tail_length_mismatch_catalog_rejects(ctest_t *test) {
    people_email_set event = {.person = 1, .email_bytes = 1, .reserved = 0};
    CHECK(test, inbox_view_bench_open(&inbox_view_roles_fold_b));
    CHECK_EQ_I64(test, inbox_view_roles_fold_stored(INBOX_FOREIGN_PEOPLE_EMAIL_SET, &event, PEOPLE_EMAIL_SET_BYTES),
                 EVTEST_INVALID);
    CHECK_EQ_U64(test, inbox_view_bench_roles(&inbox_view_roles_fold_b)->unapplied, 0);
    CHECK_EQ_U64(test, inbox_view_bench_roles(&inbox_view_roles_fold_b)->people[0].number, 0);
}

static void t_inbox_view_roles_email_set_email_too_long_catalog_rejects(ctest_t *test) {
    CHECK(test, inbox_view_bench_open(&inbox_view_roles_fold_b));
    CHECK_EQ_I64(test, inbox_view_roles_fold_email_set(1, 65, inbox_view_roles_fold_text), EVTEST_INVALID);
    CHECK_EQ_U64(test, inbox_view_bench_roles(&inbox_view_roles_fold_b)->unapplied, 0);
    CHECK_EQ_U64(test, inbox_view_bench_roles(&inbox_view_roles_fold_b)->people[0].number, 0);
}

static void t_inbox_view_roles_removed_person_zero_refused(ctest_t *test) {
    people_removed event = {.person = 0, .reserved = 0};
    CHECK(test, inbox_view_bench_open(&inbox_view_roles_fold_b));
    CHECK_EQ_I64(test, inbox_view_roles_fold_stored(INBOX_FOREIGN_PEOPLE_REMOVED, &event, PEOPLE_REMOVED_BYTES),
                 EVTEST_OK);
    inbox_view_roles_expect_empty(test, inbox_view_bench_roles(&inbox_view_roles_fold_b));
}

static void t_inbox_view_roles_removed_person_over_cap_refused(ctest_t *test) {
    people_removed event = {.person = 129, .reserved = 0};
    CHECK(test, inbox_view_bench_open(&inbox_view_roles_fold_b));
    CHECK_EQ_I64(test, inbox_view_roles_fold_stored(INBOX_FOREIGN_PEOPLE_REMOVED, &event, PEOPLE_REMOVED_BYTES),
                 EVTEST_OK);
    inbox_view_roles_expect_empty(test, inbox_view_bench_roles(&inbox_view_roles_fold_b));
}

CTEST_SUITE("inbox_view_roles_fold_refusal",
            {"inbox_view_roles_added_person_zero_refused", t_inbox_view_roles_added_person_zero_refused},
            {"inbox_view_roles_added_person_over_cap_refused", t_inbox_view_roles_added_person_over_cap_refused},
            {"inbox_view_roles_added_name_too_long_refused", t_inbox_view_roles_added_name_too_long_refused},
            {"inbox_view_roles_added_email_too_long_refused", t_inbox_view_roles_added_email_too_long_refused},
            {"inbox_view_roles_added_tail_length_mismatch_catalog_rejects",
             t_inbox_view_roles_added_tail_length_mismatch_catalog_rejects},
            {"inbox_view_roles_named_person_zero_refused", t_inbox_view_roles_named_person_zero_refused},
            {"inbox_view_roles_named_person_over_cap_refused", t_inbox_view_roles_named_person_over_cap_refused},
            {"inbox_view_roles_named_tail_length_mismatch_catalog_rejects",
             t_inbox_view_roles_named_tail_length_mismatch_catalog_rejects},
            {"inbox_view_roles_named_name_too_long_catalog_rejects",
             t_inbox_view_roles_named_name_too_long_catalog_rejects},
            {"inbox_view_roles_email_set_person_zero_refused", t_inbox_view_roles_email_set_person_zero_refused},
            {"inbox_view_roles_email_set_person_over_cap_refused",
             t_inbox_view_roles_email_set_person_over_cap_refused},
            {"inbox_view_roles_email_set_tail_length_mismatch_catalog_rejects",
             t_inbox_view_roles_email_set_tail_length_mismatch_catalog_rejects},
            {"inbox_view_roles_email_set_email_too_long_catalog_rejects",
             t_inbox_view_roles_email_set_email_too_long_catalog_rejects},
            {"inbox_view_roles_removed_person_zero_refused", t_inbox_view_roles_removed_person_zero_refused},
            {"inbox_view_roles_removed_person_over_cap_refused", t_inbox_view_roles_removed_person_over_cap_refused})
