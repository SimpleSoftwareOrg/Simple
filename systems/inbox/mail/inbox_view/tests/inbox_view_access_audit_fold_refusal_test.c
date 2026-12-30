#include <string.h>

#include "ctest/ctest.h"
#include "systems/inbox/mail/inbox_view/tests/inbox_view_bench.h"

enum {
    INBOX_VIEW_ACCESS_FOLD_ERASED_UTC = 100,
    INBOX_VIEW_ACCESS_FOLD_CAP = 256,
    INBOX_VIEW_ACCESS_FOLD_OVER_CAP = 257
};

static inbox_view_bench inbox_view_access_fold_b;

static evtest_rc inbox_view_access_fold_stored(uint16_t kind, const void *payload, uint32_t len) {
    evtest_event event = {.kind = kind, .len = len, .payload = payload,
                          .time_us = inbox_view_access_fold_b.time_us, .stored = true};
    return evtest_kit_fold(&inbox_view_access_fold_b.kit, &event);
}

static bool inbox_view_access_fold_erased_many(uint32_t count) {
    for (uint32_t index = 0; index < count; index++) {
        uint32_t number = index + 1U;
        mail_thread_erased erased = {.erased_utc = INBOX_VIEW_ACCESS_FOLD_ERASED_UTC, .person = 1};
        memcpy(erased.thread_id, &number, sizeof number);
        if (!inbox_view_bench_step(&inbox_view_access_fold_b, MAIL_THREAD_ERASED, &erased, sizeof erased)) {
            return false;
        }
    }
    return true;
}

static void inbox_view_access_expect_empty(ctest_t *test, const inbox_view_access_book *access) {
    CHECK_EQ_U64(test, access->unapplied, 1);
    CHECK_EQ_U64(test, access->grant_count, 0);
    CHECK_EQ_U64(test, access->erased_count, 0);
    CHECK_EQ_U64(test, access->grants[0].used, 0);
    CHECK_EQ_U64(test, access->erased[0].used, 0);
}

static void t_inbox_view_access_set_person_zero_refused(ctest_t *test) {
    mail_access_set access = {.end_utc = 0, .person = 0, .enabled = 1};
    CHECK(test, inbox_view_bench_open(&inbox_view_access_fold_b));
    CHECK_EQ_I64(test, inbox_view_access_fold_stored(MAIL_ACCESS_SET, &access, MAIL_ACCESS_SET_BYTES), EVTEST_OK);
    inbox_view_access_expect_empty(test, inbox_view_bench_access(&inbox_view_access_fold_b));
}

static void t_inbox_view_access_set_enabled_above_one_refused(ctest_t *test) {
    mail_access_set access = {.end_utc = 0, .person = 1, .enabled = 2};
    CHECK(test, inbox_view_bench_open(&inbox_view_access_fold_b));
    CHECK_EQ_I64(test, inbox_view_access_fold_stored(MAIL_ACCESS_SET, &access, MAIL_ACCESS_SET_BYTES), EVTEST_OK);
    inbox_view_access_expect_empty(test, inbox_view_bench_access(&inbox_view_access_fold_b));
}

static void t_inbox_view_access_set_negative_end_refused(ctest_t *test) {
    mail_access_set access = {.end_utc = -1, .person = 1, .enabled = 1};
    CHECK(test, inbox_view_bench_open(&inbox_view_access_fold_b));
    CHECK_EQ_I64(test, inbox_view_access_fold_stored(MAIL_ACCESS_SET, &access, MAIL_ACCESS_SET_BYTES), EVTEST_OK);
    inbox_view_access_expect_empty(test, inbox_view_bench_access(&inbox_view_access_fold_b));
}

static void t_inbox_view_access_set_reserved_nonzero_catalog_rejects(ctest_t *test) {
    mail_access_set access = {.end_utc = 0, .person = 1, .enabled = 1};
    const inbox_view_access_book *book;
    access.reserved[0] = 1U;
    CHECK(test, inbox_view_bench_open(&inbox_view_access_fold_b));
    CHECK_EQ_I64(test, inbox_view_access_fold_stored(MAIL_ACCESS_SET, &access, MAIL_ACCESS_SET_BYTES),
                 EVTEST_INVALID);
    book = inbox_view_bench_access(&inbox_view_access_fold_b);
    CHECK_EQ_U64(test, book->unapplied, 0);
    CHECK_EQ_U64(test, book->grant_count, 0);
    CHECK_EQ_U64(test, book->grants[0].used, 0);
}

static void t_inbox_view_thread_erased_person_zero_refused(ctest_t *test) {
    mail_thread_erased erased = {.erased_utc = INBOX_VIEW_ACCESS_FOLD_ERASED_UTC, .person = 0};
    erased.thread_id[0] = 1U;
    CHECK(test, inbox_view_bench_open(&inbox_view_access_fold_b));
    CHECK_EQ_I64(test, inbox_view_access_fold_stored(MAIL_THREAD_ERASED, &erased, MAIL_THREAD_ERASED_BYTES),
                 EVTEST_OK);
    inbox_view_access_expect_empty(test, inbox_view_bench_access(&inbox_view_access_fold_b));
}

static void t_inbox_view_thread_erased_negative_time_refused(ctest_t *test) {
    mail_thread_erased erased = {.erased_utc = -1, .person = 1};
    erased.thread_id[0] = 1U;
    CHECK(test, inbox_view_bench_open(&inbox_view_access_fold_b));
    CHECK_EQ_I64(test, inbox_view_access_fold_stored(MAIL_THREAD_ERASED, &erased, MAIL_THREAD_ERASED_BYTES),
                 EVTEST_OK);
    inbox_view_access_expect_empty(test, inbox_view_bench_access(&inbox_view_access_fold_b));
}

static void t_inbox_view_thread_erased_zero_thread_refused(ctest_t *test) {
    mail_thread_erased erased = {.erased_utc = INBOX_VIEW_ACCESS_FOLD_ERASED_UTC, .person = 1};
    CHECK(test, inbox_view_bench_open(&inbox_view_access_fold_b));
    CHECK_EQ_I64(test, inbox_view_access_fold_stored(MAIL_THREAD_ERASED, &erased, MAIL_THREAD_ERASED_BYTES),
                 EVTEST_OK);
    inbox_view_access_expect_empty(test, inbox_view_bench_access(&inbox_view_access_fold_b));
}

static void t_inbox_view_thread_erased_reserved_nonzero_catalog_rejects(ctest_t *test) {
    mail_thread_erased erased = {.erased_utc = INBOX_VIEW_ACCESS_FOLD_ERASED_UTC, .person = 1};
    const inbox_view_access_book *book;
    erased.thread_id[0] = 1U;
    erased.reserved[0] = 1U;
    CHECK(test, inbox_view_bench_open(&inbox_view_access_fold_b));
    CHECK_EQ_I64(test, inbox_view_access_fold_stored(MAIL_THREAD_ERASED, &erased, MAIL_THREAD_ERASED_BYTES),
                 EVTEST_INVALID);
    book = inbox_view_bench_access(&inbox_view_access_fold_b);
    CHECK_EQ_U64(test, book->unapplied, 0);
    CHECK_EQ_U64(test, book->erased_count, 0);
    CHECK_EQ_U64(test, book->erased[0].used, 0);
}

static void t_inbox_view_thread_erased_full_refused(ctest_t *test) {
    uint8_t first_id[MAIL_ID_BYTES] = {0};
    uint32_t first_number = 1U;
    uint32_t extra_number = INBOX_VIEW_ACCESS_FOLD_OVER_CAP;
    mail_thread_erased extra = {.erased_utc = INBOX_VIEW_ACCESS_FOLD_ERASED_UTC, .person = 1};
    const inbox_view_access_book *book;
    memcpy(first_id, &first_number, sizeof first_number);
    memcpy(extra.thread_id, &extra_number, sizeof extra_number);
    CHECK(test, inbox_view_bench_open(&inbox_view_access_fold_b));
    CHECK(test, inbox_view_access_fold_erased_many(INBOX_VIEW_ACCESS_FOLD_CAP));
    book = inbox_view_bench_access(&inbox_view_access_fold_b);
    CHECK_EQ_U64(test, book->erased_count, 256);
    CHECK_EQ_U64(test, book->unapplied, 0);
    CHECK(test, inbox_view_bench_step(&inbox_view_access_fold_b, MAIL_THREAD_ERASED, &extra, sizeof extra));
    book = inbox_view_bench_access(&inbox_view_access_fold_b);
    CHECK_EQ_U64(test, book->erased_count, 256);
    CHECK_EQ_U64(test, book->unapplied, 1);
    CHECK(test, inbox_view_thread_erased(book, first_id));
    CHECK(test, !inbox_view_thread_erased(book, extra.thread_id));
}

static void t_inbox_view_audit_viewed_outcome_zero_dropped(ctest_t *test) {
    mail_inbox_viewed viewed = {.person = 1, .items = 1, .action = MAIL_INBOX_ACTION_GET,
                                .outcome = 0, .caller = CALL_CALLER_PERSON};
    const inbox_view_audit_book *audit;
    CHECK(test, inbox_view_bench_open(&inbox_view_access_fold_b));
    CHECK_EQ_I64(test, inbox_view_access_fold_stored(MAIL_INBOX_VIEWED, &viewed, MAIL_INBOX_VIEWED_BYTES),
                 EVTEST_OK);
    audit = inbox_view_bench_audit(&inbox_view_access_fold_b);
    CHECK_EQ_U64(test, audit->allowed_total, 0);
    CHECK_EQ_U64(test, audit->refused_total, 0);
    CHECK_EQ_U64(test, audit->allowed_next, 0);
    CHECK_EQ_U64(test, audit->refused_next, 0);
}

static void t_inbox_view_audit_viewed_outcome_five_dropped(ctest_t *test) {
    mail_inbox_viewed viewed = {.person = 1, .items = 1, .action = MAIL_INBOX_ACTION_GET,
                                .outcome = 5, .caller = CALL_CALLER_PERSON};
    const inbox_view_audit_book *audit;
    CHECK(test, inbox_view_bench_open(&inbox_view_access_fold_b));
    CHECK_EQ_I64(test, inbox_view_access_fold_stored(MAIL_INBOX_VIEWED, &viewed, MAIL_INBOX_VIEWED_BYTES),
                 EVTEST_OK);
    audit = inbox_view_bench_audit(&inbox_view_access_fold_b);
    CHECK_EQ_U64(test, audit->allowed_total, 0);
    CHECK_EQ_U64(test, audit->refused_total, 0);
}

static void t_inbox_view_audit_viewed_action_above_audit_dropped(ctest_t *test) {
    mail_inbox_viewed viewed = {.person = 1, .items = 1, .action = 12,
                                .outcome = MAIL_INBOX_AUDIT_ALLOWED, .caller = CALL_CALLER_PERSON};
    const inbox_view_audit_book *audit;
    CHECK(test, inbox_view_bench_open(&inbox_view_access_fold_b));
    CHECK_EQ_I64(test, inbox_view_access_fold_stored(MAIL_INBOX_VIEWED, &viewed, MAIL_INBOX_VIEWED_BYTES),
                 EVTEST_OK);
    audit = inbox_view_bench_audit(&inbox_view_access_fold_b);
    CHECK_EQ_U64(test, audit->allowed_total, 0);
    CHECK_EQ_U64(test, audit->refused_total, 0);
}

static void t_inbox_view_audit_viewed_caller_zero_dropped(ctest_t *test) {
    mail_inbox_viewed viewed = {.person = 1, .items = 1, .action = MAIL_INBOX_ACTION_GET,
                                .outcome = MAIL_INBOX_AUDIT_ALLOWED, .caller = 0};
    const inbox_view_audit_book *audit;
    CHECK(test, inbox_view_bench_open(&inbox_view_access_fold_b));
    CHECK_EQ_I64(test, inbox_view_access_fold_stored(MAIL_INBOX_VIEWED, &viewed, MAIL_INBOX_VIEWED_BYTES),
                 EVTEST_OK);
    audit = inbox_view_bench_audit(&inbox_view_access_fold_b);
    CHECK_EQ_U64(test, audit->allowed_total, 0);
    CHECK_EQ_U64(test, audit->refused_total, 0);
}

static void t_inbox_view_audit_viewed_caller_above_inbox_dropped(ctest_t *test) {
    mail_inbox_viewed viewed = {.person = 1, .items = 1, .action = MAIL_INBOX_ACTION_GET,
                                .outcome = MAIL_INBOX_AUDIT_ALLOWED, .caller = 6};
    const inbox_view_audit_book *audit;
    CHECK(test, inbox_view_bench_open(&inbox_view_access_fold_b));
    CHECK_EQ_I64(test, inbox_view_access_fold_stored(MAIL_INBOX_VIEWED, &viewed, MAIL_INBOX_VIEWED_BYTES),
                 EVTEST_OK);
    audit = inbox_view_bench_audit(&inbox_view_access_fold_b);
    CHECK_EQ_U64(test, audit->allowed_total, 0);
    CHECK_EQ_U64(test, audit->refused_total, 0);
}

static void t_inbox_view_audit_viewed_workers_kept(ctest_t *test) {
    mail_inbox_viewed viewed = {.person = 1, .items = 1, .action = MAIL_INBOX_ACTION_GET,
                                .outcome = MAIL_INBOX_AUDIT_ALLOWED, .caller = 4};
    CHECK(test, inbox_view_bench_open(&inbox_view_access_fold_b));
    CHECK_EQ_I64(test, inbox_view_access_fold_stored(MAIL_INBOX_VIEWED, &viewed, MAIL_INBOX_VIEWED_BYTES),
                 EVTEST_OK);
    viewed.caller = 5;
    CHECK_EQ_I64(test, inbox_view_access_fold_stored(MAIL_INBOX_VIEWED, &viewed, MAIL_INBOX_VIEWED_BYTES),
                 EVTEST_OK);
    CHECK_EQ_U64(test, inbox_view_bench_audit(&inbox_view_access_fold_b)->allowed_total, 2);
}

static void t_inbox_view_audit_viewed_reserved_nonzero_catalog_rejects(ctest_t *test) {
    mail_inbox_viewed viewed = {.person = 1, .items = 1, .action = MAIL_INBOX_ACTION_GET,
                                .outcome = MAIL_INBOX_AUDIT_ALLOWED, .caller = CALL_CALLER_PERSON};
    const inbox_view_audit_book *audit;
    viewed.reserved[0] = 1U;
    CHECK(test, inbox_view_bench_open(&inbox_view_access_fold_b));
    CHECK_EQ_I64(test, inbox_view_access_fold_stored(MAIL_INBOX_VIEWED, &viewed, MAIL_INBOX_VIEWED_BYTES),
                 EVTEST_INVALID);
    audit = inbox_view_bench_audit(&inbox_view_access_fold_b);
    CHECK_EQ_U64(test, audit->allowed_total, 0);
    CHECK_EQ_U64(test, audit->refused_total, 0);
}

CTEST_SUITE("inbox_view_access_audit_fold_refusal",
            {"inbox_view_access_set_person_zero_refused", t_inbox_view_access_set_person_zero_refused},
            {"inbox_view_access_set_enabled_above_one_refused",
             t_inbox_view_access_set_enabled_above_one_refused},
            {"inbox_view_access_set_negative_end_refused", t_inbox_view_access_set_negative_end_refused},
            {"inbox_view_access_set_reserved_nonzero_catalog_rejects",
             t_inbox_view_access_set_reserved_nonzero_catalog_rejects},
            {"inbox_view_thread_erased_person_zero_refused", t_inbox_view_thread_erased_person_zero_refused},
            {"inbox_view_thread_erased_negative_time_refused",
             t_inbox_view_thread_erased_negative_time_refused},
            {"inbox_view_thread_erased_zero_thread_refused", t_inbox_view_thread_erased_zero_thread_refused},
            {"inbox_view_thread_erased_reserved_nonzero_catalog_rejects",
             t_inbox_view_thread_erased_reserved_nonzero_catalog_rejects},
            {"inbox_view_thread_erased_full_refused", t_inbox_view_thread_erased_full_refused},
            {"inbox_view_audit_viewed_outcome_zero_dropped", t_inbox_view_audit_viewed_outcome_zero_dropped},
            {"inbox_view_audit_viewed_outcome_five_dropped", t_inbox_view_audit_viewed_outcome_five_dropped},
            {"inbox_view_audit_viewed_action_above_audit_dropped",
             t_inbox_view_audit_viewed_action_above_audit_dropped},
            {"inbox_view_audit_viewed_caller_zero_dropped", t_inbox_view_audit_viewed_caller_zero_dropped},
            {"inbox_view_audit_viewed_caller_above_inbox_dropped",
             t_inbox_view_audit_viewed_caller_above_inbox_dropped},
            {"inbox_view_audit_viewed_workers_kept", t_inbox_view_audit_viewed_workers_kept},
            {"inbox_view_audit_viewed_reserved_nonzero_catalog_rejects",
             t_inbox_view_audit_viewed_reserved_nonzero_catalog_rejects})
