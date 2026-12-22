#include <string.h>

#include "ctest/ctest.h"
#include "systems/inbox/mail/inbox_view/tests/inbox_view_bench.h"

enum {
    INBOX_VIEW_OWNERS_FOLD_TAIL_MAX = 512,
    INBOX_VIEW_OWNERS_FOLD_LONG_BYTES = 65
};

static inbox_view_bench inbox_view_owners_fold_b;
static unsigned char inbox_view_owners_fold_tail[INBOX_VIEW_OWNERS_FOLD_TAIL_MAX];
static char inbox_view_owners_fold_text[INBOX_VIEW_OWNERS_FOLD_LONG_BYTES];

static evtest_rc inbox_view_owners_fold_stored(uint16_t kind, const void *payload, uint32_t len) {
    evtest_event event = {.kind = kind, .len = len, .payload = payload,
                          .time_us = inbox_view_owners_fold_b.time_us, .stored = true};
    return evtest_kit_fold(&inbox_view_owners_fold_b.kit, &event);
}

static evtest_rc inbox_view_owners_fold_seed(const people_owners_seeded *event, const char *tail) {
    uint32_t tail_bytes = event->email_1_bytes;
    tail_bytes += event->email_2_bytes;
    tail_bytes += event->email_3_bytes;
    tail_bytes += event->email_4_bytes;
    if (tail_bytes > INBOX_VIEW_OWNERS_FOLD_TAIL_MAX - PEOPLE_OWNERS_SEEDED_BYTES) return EVTEST_ARG;
    memcpy(inbox_view_owners_fold_tail, event, sizeof *event);
    if (tail_bytes > 0U) memcpy(inbox_view_owners_fold_tail + PEOPLE_OWNERS_SEEDED_BYTES, tail, tail_bytes);
    return inbox_view_owners_fold_stored(INBOX_FOREIGN_PEOPLE_OWNERS_SEEDED, inbox_view_owners_fold_tail,
                                         PEOPLE_OWNERS_SEEDED_BYTES + tail_bytes);
}

static void inbox_view_owners_expect_empty(ctest_t *test, const inbox_view_roles_book *roles) {
    CHECK_EQ_U64(test, roles->unapplied, 1);
    CHECK_EQ_U64(test, roles->owner_count, 0);
    CHECK_EQ_U64(test, roles->owners_held, 0);
    CHECK_EQ_U64(test, roles->owner_bytes[0], 0);
}

static void t_inbox_view_owners_count_over_max_refused(ctest_t *test) {
    people_owners_seeded event = {.count = 5};
    CHECK(test, inbox_view_bench_open(&inbox_view_owners_fold_b));
    CHECK_EQ_I64(test, inbox_view_owners_fold_seed(&event, inbox_view_owners_fold_text), EVTEST_OK);
    inbox_view_owners_expect_empty(test, inbox_view_bench_roles(&inbox_view_owners_fold_b));
}

static void t_inbox_view_owners_unlisted_length_nonzero_refused(ctest_t *test) {
    people_owners_seeded event = {.count = 0, .email_1_bytes = 3};
    CHECK(test, inbox_view_bench_open(&inbox_view_owners_fold_b));
    CHECK_EQ_I64(test, inbox_view_owners_fold_seed(&event, inbox_view_owners_fold_text), EVTEST_OK);
    inbox_view_owners_expect_empty(test, inbox_view_bench_roles(&inbox_view_owners_fold_b));
}

static void t_inbox_view_owners_listed_length_below_min_refused(ctest_t *test) {
    people_owners_seeded event = {.count = 1, .email_1_bytes = 2};
    CHECK(test, inbox_view_bench_open(&inbox_view_owners_fold_b));
    CHECK_EQ_I64(test, inbox_view_owners_fold_seed(&event, inbox_view_owners_fold_text), EVTEST_OK);
    inbox_view_owners_expect_empty(test, inbox_view_bench_roles(&inbox_view_owners_fold_b));
}

static void t_inbox_view_owners_listed_length_above_max_refused(ctest_t *test) {
    people_owners_seeded event = {.count = 1, .email_1_bytes = 65};
    CHECK(test, inbox_view_bench_open(&inbox_view_owners_fold_b));
    CHECK_EQ_I64(test, inbox_view_owners_fold_seed(&event, inbox_view_owners_fold_text), EVTEST_OK);
    inbox_view_owners_expect_empty(test, inbox_view_bench_roles(&inbox_view_owners_fold_b));
}

static void t_inbox_view_owners_tail_length_mismatch_catalog_rejects(ctest_t *test) {
    people_owners_seeded event = {.count = 1, .email_1_bytes = 3};
    const inbox_view_roles_book *roles;
    CHECK(test, inbox_view_bench_open(&inbox_view_owners_fold_b));
    CHECK_EQ_I64(test, inbox_view_owners_fold_stored(INBOX_FOREIGN_PEOPLE_OWNERS_SEEDED, &event,
                                                    PEOPLE_OWNERS_SEEDED_BYTES), EVTEST_INVALID);
    roles = inbox_view_bench_roles(&inbox_view_owners_fold_b);
    CHECK_EQ_U64(test, roles->unapplied, 0);
    CHECK_EQ_U64(test, roles->owner_count, 0);
    CHECK_EQ_U64(test, roles->owners_held, 0);
}

static void t_inbox_view_owners_reserved_nonzero_catalog_rejects(ctest_t *test) {
    people_owners_seeded event = {.count = 0};
    const inbox_view_roles_book *roles;
    event.reserved[0] = 1U;
    CHECK(test, inbox_view_bench_open(&inbox_view_owners_fold_b));
    CHECK_EQ_I64(test, inbox_view_owners_fold_stored(INBOX_FOREIGN_PEOPLE_OWNERS_SEEDED, &event,
                                                    PEOPLE_OWNERS_SEEDED_BYTES), EVTEST_INVALID);
    roles = inbox_view_bench_roles(&inbox_view_owners_fold_b);
    CHECK_EQ_U64(test, roles->unapplied, 0);
    CHECK_EQ_U64(test, roles->owner_count, 0);
    CHECK_EQ_U64(test, roles->owners_held, 0);
}

CTEST_SUITE("inbox_view_owners_fold_refusal",
            {"inbox_view_owners_count_over_max_refused", t_inbox_view_owners_count_over_max_refused},
            {"inbox_view_owners_unlisted_length_nonzero_refused",
             t_inbox_view_owners_unlisted_length_nonzero_refused},
            {"inbox_view_owners_listed_length_below_min_refused",
             t_inbox_view_owners_listed_length_below_min_refused},
            {"inbox_view_owners_listed_length_above_max_refused",
             t_inbox_view_owners_listed_length_above_max_refused},
            {"inbox_view_owners_tail_length_mismatch_catalog_rejects",
             t_inbox_view_owners_tail_length_mismatch_catalog_rejects},
            {"inbox_view_owners_reserved_nonzero_catalog_rejects",
             t_inbox_view_owners_reserved_nonzero_catalog_rejects})
