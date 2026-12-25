#include <string.h>

#include "ctest/ctest.h"
#include "systems/inbox/mail/mail_link/tests/mail_link_bench.h"

static mail_link_bench mail_link_audit_audit_bench;

static mail_link_viewed mail_link_audit_audit_make(uint8_t outcome, uint32_t person, uint8_t action) {
    mail_link_viewed viewed = {.conn = 1U, .person = person, .items = 1U, .action = action,
                               .outcome = outcome, .caller = CALL_CALLER_PERSON};
    memset(viewed.thread_id, 0x11, sizeof viewed.thread_id);
    return viewed;
}

static bool mail_link_audit_audit_fold(const mail_link_viewed *viewed) {
    return mail_link_bench_fold_raw(&mail_link_audit_audit_bench, MAIL_LINK_VIEWED, viewed, sizeof *viewed);
}

static evtest_rc mail_link_audit_audit_fold_rc(const mail_link_viewed *viewed) {
    evtest_event event = {.kind = MAIL_LINK_VIEWED, .len = sizeof *viewed, .payload = viewed,
                          .time_us = mail_link_audit_audit_bench.time_us, .stored = true};
    return evtest_kit_fold(&mail_link_audit_audit_bench.kit, &event);
}

static bool mail_link_audit_audit_fold_row(uint8_t outcome, uint32_t person, uint8_t action) {
    mail_link_viewed viewed = mail_link_audit_audit_make(outcome, person, action);
    return mail_link_audit_audit_fold(&viewed);
}

static void mail_link_audit_audit_refuses_outcome_zero(ctest_t *test) {
    mail_link_viewed viewed = mail_link_audit_audit_make(0U, 1U, 1U);
    CHECK(test, mail_link_bench_open(&mail_link_audit_audit_bench));
    CHECK(test, mail_link_audit_audit_fold(&viewed));
    CHECK_EQ_U64(test, mail_link_audit_held(mail_link_bench_audit(), false), 0);
    CHECK_EQ_U64(test, mail_link_audit_held(mail_link_bench_audit(), true), 0);
    CHECK(test, mail_link_audit_newest(mail_link_bench_audit(), false, 0) == NULL);
}

static void mail_link_audit_audit_refuses_outcome_five(ctest_t *test) {
    mail_link_viewed viewed = mail_link_audit_audit_make(5U, 1U, 1U);
    CHECK(test, mail_link_bench_open(&mail_link_audit_audit_bench));
    CHECK(test, mail_link_audit_audit_fold(&viewed));
    CHECK_EQ_U64(test, mail_link_audit_held(mail_link_bench_audit(), false), 0);
    CHECK_EQ_U64(test, mail_link_audit_held(mail_link_bench_audit(), true), 0);
}

static void mail_link_audit_audit_refuses_action_three(ctest_t *test) {
    mail_link_viewed viewed = mail_link_audit_audit_make(1U, 1U, 3U);
    CHECK(test, mail_link_bench_open(&mail_link_audit_audit_bench));
    CHECK(test, mail_link_audit_audit_fold(&viewed));
    CHECK_EQ_U64(test, mail_link_audit_held(mail_link_bench_audit(), false), 0);
    CHECK_EQ_U64(test, mail_link_audit_held(mail_link_bench_audit(), true), 0);
}

static void mail_link_audit_audit_refuses_caller_zero(ctest_t *test) {
    mail_link_viewed viewed = mail_link_audit_audit_make(1U, 1U, 1U);
    viewed.caller = 0U;
    CHECK(test, mail_link_bench_open(&mail_link_audit_audit_bench));
    CHECK(test, mail_link_audit_audit_fold(&viewed));
    CHECK_EQ_U64(test, mail_link_audit_held(mail_link_bench_audit(), false), 0);
    CHECK_EQ_U64(test, mail_link_audit_held(mail_link_bench_audit(), true), 0);
}

static void mail_link_audit_audit_refuses_caller_six(ctest_t *test) {
    mail_link_viewed viewed = mail_link_audit_audit_make(1U, 1U, 1U);
    viewed.caller = 6U;
    CHECK(test, mail_link_bench_open(&mail_link_audit_audit_bench));
    CHECK(test, mail_link_audit_audit_fold(&viewed));
    CHECK_EQ_U64(test, mail_link_audit_held(mail_link_bench_audit(), false), 0);
    CHECK_EQ_U64(test, mail_link_audit_held(mail_link_bench_audit(), true), 0);
}

static void mail_link_audit_audit_keeps_the_workers(ctest_t *test) {
    mail_link_viewed viewed = mail_link_audit_audit_make(1U, 1U, 1U);
    CHECK(test, mail_link_bench_open(&mail_link_audit_audit_bench));
    viewed.caller = 4U;
    CHECK(test, mail_link_audit_audit_fold(&viewed));
    CHECK_EQ_U64(test, mail_link_audit_held(mail_link_bench_audit(), false), 1);
    viewed.caller = 5U;
    CHECK(test, mail_link_audit_audit_fold(&viewed));
    CHECK_EQ_U64(test, mail_link_audit_held(mail_link_bench_audit(), false), 2);
}

static void mail_link_audit_audit_refuses_reserved_nonzero(ctest_t *test) {
    mail_link_viewed viewed = mail_link_audit_audit_make(1U, 1U, 1U);
    viewed.reserved[0] = 1U;
    CHECK(test, mail_link_bench_open(&mail_link_audit_audit_bench));
    CHECK_EQ_I64(test, mail_link_audit_audit_fold_rc(&viewed), EVTEST_INVALID);
    CHECK_EQ_U64(test, mail_link_audit_held(mail_link_bench_audit(), false), 0);
    CHECK_EQ_U64(test, mail_link_audit_held(mail_link_bench_audit(), true), 0);
}

static void mail_link_audit_audit_refuses_null_audit_accessors(ctest_t *test) {
    CHECK(test, mail_link_bench_open(&mail_link_audit_audit_bench));
    CHECK_EQ_U64(test, mail_link_audit_held(NULL, false), 0);
    CHECK_EQ_U64(test, mail_link_audit_held(NULL, true), 0);
    CHECK(test, mail_link_audit_newest(NULL, false, 0) == NULL);
    CHECK(test, mail_link_audit_newest(NULL, true, 0) == NULL);
    CHECK(test, mail_link_audit_newest(mail_link_bench_audit(), false, 0) == NULL);
    CHECK(test, mail_link_audit_newest(mail_link_bench_audit(), true, 0) == NULL);
}

static void mail_link_audit_audit_allowed_ring_holds_2048(ctest_t *test) {
    const mail_link_audit_book *audit;
    CHECK(test, mail_link_bench_open(&mail_link_audit_audit_bench));
    for (uint32_t index = 0; index < 2048U; index++) {
        CHECK(test, mail_link_audit_audit_fold_row(1U, index + 1U, 1U));
    }
    audit = mail_link_bench_audit();
    CHECK_EQ_U64(test, mail_link_audit_held(audit, false), 2048);
    CHECK_EQ_U64(test, mail_link_audit_held(audit, true), 0);
    CHECK_EQ_U64(test, audit->allowed_older, 0);
    CHECK_EQ_U64(test, mail_link_audit_newest(audit, false, 0)->person, 2048);
    CHECK_EQ_U64(test, mail_link_audit_newest(audit, false, 2047)->person, 1);
    CHECK(test, mail_link_audit_newest(audit, false, 2048) == NULL);
}

static void mail_link_audit_audit_allowed_ring_wraps_at_2049(ctest_t *test) {
    const mail_link_audit_book *audit;
    CHECK(test, mail_link_bench_open(&mail_link_audit_audit_bench));
    for (uint32_t index = 0; index < 2049U; index++) {
        CHECK(test, mail_link_audit_audit_fold_row(1U, index + 1U, 1U));
    }
    audit = mail_link_bench_audit();
    CHECK_EQ_U64(test, mail_link_audit_held(audit, false), 2048);
    CHECK_EQ_U64(test, audit->allowed_older, 1);
    CHECK_EQ_U64(test, audit->allowed_total, 2049);
    CHECK_EQ_U64(test, mail_link_audit_newest(audit, false, 0)->person, 2049);
    CHECK_EQ_U64(test, mail_link_audit_newest(audit, false, 1)->person, 2048);
    CHECK_EQ_U64(test, mail_link_audit_newest(audit, false, 2047)->person, 2);
    CHECK(test, mail_link_audit_newest(audit, false, 2048) == NULL);
}

static void mail_link_audit_audit_refused_ring_holds_2048(ctest_t *test) {
    const mail_link_audit_book *audit;
    CHECK(test, mail_link_bench_open(&mail_link_audit_audit_bench));
    for (uint32_t index = 0; index < 2048U; index++) {
        CHECK(test, mail_link_audit_audit_fold_row(2U, index + 1U, 1U));
    }
    audit = mail_link_bench_audit();
    CHECK_EQ_U64(test, mail_link_audit_held(audit, true), 2048);
    CHECK_EQ_U64(test, mail_link_audit_held(audit, false), 0);
    CHECK_EQ_U64(test, audit->refused_older, 0);
    CHECK_EQ_U64(test, mail_link_audit_newest(audit, true, 0)->person, 2048);
    CHECK_EQ_U64(test, mail_link_audit_newest(audit, true, 2047)->person, 1);
    CHECK(test, mail_link_audit_newest(audit, true, 2048) == NULL);
}

static void mail_link_audit_audit_refused_ring_wraps_at_2049(ctest_t *test) {
    const mail_link_audit_book *audit;
    CHECK(test, mail_link_bench_open(&mail_link_audit_audit_bench));
    for (uint32_t index = 0; index < 2049U; index++) {
        CHECK(test, mail_link_audit_audit_fold_row(2U, index + 1U, 1U));
    }
    audit = mail_link_bench_audit();
    CHECK_EQ_U64(test, mail_link_audit_held(audit, true), 2048);
    CHECK_EQ_U64(test, mail_link_audit_held(audit, false), 0);
    CHECK_EQ_U64(test, audit->refused_older, 1);
    CHECK_EQ_U64(test, audit->refused_total, 2049);
    CHECK_EQ_U64(test, mail_link_audit_newest(audit, true, 0)->person, 2049);
    CHECK_EQ_U64(test, mail_link_audit_newest(audit, true, 1)->person, 2048);
    CHECK_EQ_U64(test, mail_link_audit_newest(audit, true, 2047)->person, 2);
    CHECK(test, mail_link_audit_newest(audit, true, 2048) == NULL);
}

static void mail_link_audit_audit_refused_folds_after_64_singles(ctest_t *test) {
    const mail_link_audit_book *audit;
    const mail_link_audit_row *newest;
    CHECK(test, mail_link_bench_open(&mail_link_audit_audit_bench));
    for (uint32_t index = 0; index < 65U; index++) {
        CHECK(test, mail_link_audit_audit_fold_row(2U, 1U, 1U));
        mail_link_audit_audit_bench.time_us += 1000;
    }
    audit = mail_link_bench_audit();
    CHECK_EQ_U64(test, mail_link_audit_held(audit, true), 65);
    newest = mail_link_audit_newest(audit, true, 0);
    CHECK(test, newest != NULL);
    CHECK_EQ_U64(test, newest->rest, 1);
    CHECK_EQ_U64(test, newest->calls, 1);
    CHECK_EQ_U64(test, newest->action, 0);
    CHECK_EQ_U64(test, newest->items, 0);
    CHECK_EQ_U64(test, newest->outcome, 2);
    CHECK_EQ_U64(test, mail_link_audit_newest(audit, true, 1)->rest, 0);
    CHECK(test, mail_link_audit_audit_fold_row(2U, 1U, 1U));
    CHECK_EQ_U64(test, mail_link_audit_held(audit, true), 65);
    CHECK_EQ_U64(test, mail_link_audit_newest(audit, true, 0)->calls, 2);
}

static void mail_link_audit_audit_refused_new_day_starts_fresh(ctest_t *test) {
    const mail_link_audit_book *audit;
    CHECK(test, mail_link_bench_open(&mail_link_audit_audit_bench));
    for (uint32_t index = 0; index < 65U; index++) {
        CHECK(test, mail_link_audit_audit_fold_row(2U, 1U, 1U));
    }
    mail_link_audit_audit_bench.time_us += 86400000000LL;
    CHECK(test, mail_link_audit_audit_fold_row(2U, 1U, 1U));
    audit = mail_link_bench_audit();
    CHECK_EQ_U64(test, mail_link_audit_held(audit, true), 66);
    CHECK_EQ_U64(test, mail_link_audit_newest(audit, true, 0)->rest, 0);
    CHECK_EQ_U64(test, mail_link_audit_newest(audit, true, 0)->calls, 1);
    CHECK_EQ_U64(test, mail_link_audit_newest(audit, true, 1)->rest, 1);
}

static void mail_link_audit_audit_day_clamps_extremes(ctest_t *test) {
    const mail_link_audit_book *audit;
    CHECK(test, mail_link_bench_open(&mail_link_audit_audit_bench));
    mail_link_audit_audit_bench.time_us = INT64_MAX;
    CHECK(test, mail_link_audit_audit_fold_row(1U, 1U, 1U));
    audit = mail_link_bench_audit();
    CHECK_EQ_I64(test, mail_link_audit_newest(audit, false, 0)->day, 106751991);
    mail_link_audit_audit_bench.time_us = INT64_MIN;
    CHECK(test, mail_link_audit_audit_fold_row(2U, 1U, 1U));
    CHECK_EQ_I64(test, mail_link_audit_newest(audit, true, 0)->day, -106751992);
    mail_link_audit_audit_bench.time_us = -1;
    CHECK(test, mail_link_audit_audit_fold_row(1U, 2U, 1U));
    CHECK_EQ_I64(test, mail_link_audit_newest(audit, false, 0)->day, -1);
}


static void mail_link_audit_audit_cap_ignores_caller(ctest_t *test) {
    const mail_link_audit_book *audit;
    const mail_link_audit_row *newest;
    CHECK(test, mail_link_bench_open(&mail_link_audit_audit_bench));
    for (uint32_t index = 0; index < 100U; index++) {
        mail_link_viewed viewed = mail_link_audit_audit_make(2U, 1U, 1U);
        viewed.caller = (index % 2U) == 0U ? CALL_CALLER_PERSON : CALL_CALLER_READER;
        CHECK(test, mail_link_audit_audit_fold(&viewed));
    }
    audit = mail_link_bench_audit();
    CHECK_EQ_U64(test, mail_link_audit_held(audit, true), 65);
    CHECK_EQ_U64(test, audit->refused_older, 0);
    newest = mail_link_audit_newest(audit, true, 0);
    CHECK(test, newest != NULL);
    CHECK_EQ_U64(test, newest->rest, 1);
    CHECK_EQ_U64(test, newest->calls, 36);
    CHECK_EQ_U64(test, mail_link_audit_newest(audit, true, 1)->rest, 0);
}

CTEST_SUITE("mail_link_audit_audit",
            {"refuses_outcome_zero", mail_link_audit_audit_refuses_outcome_zero},
            {"refuses_outcome_five", mail_link_audit_audit_refuses_outcome_five},
            {"refuses_action_three", mail_link_audit_audit_refuses_action_three},
            {"refuses_caller_zero", mail_link_audit_audit_refuses_caller_zero},
            {"refuses_caller_six", mail_link_audit_audit_refuses_caller_six},
            {"keeps_the_workers", mail_link_audit_audit_keeps_the_workers},
            {"refuses_reserved_nonzero", mail_link_audit_audit_refuses_reserved_nonzero},
            {"refuses_null_audit_accessors", mail_link_audit_audit_refuses_null_audit_accessors},
            {"allowed_ring_holds_2048", mail_link_audit_audit_allowed_ring_holds_2048},
            {"allowed_ring_wraps_at_2049", mail_link_audit_audit_allowed_ring_wraps_at_2049},
            {"refused_ring_holds_2048", mail_link_audit_audit_refused_ring_holds_2048},
            {"refused_ring_wraps_at_2049", mail_link_audit_audit_refused_ring_wraps_at_2049},
            {"refused_folds_after_64_singles", mail_link_audit_audit_refused_folds_after_64_singles},
            {"refused_new_day_starts_fresh", mail_link_audit_audit_refused_new_day_starts_fresh},
            {"day_clamps_extremes", mail_link_audit_audit_day_clamps_extremes},
            {"cap_ignores_caller", mail_link_audit_audit_cap_ignores_caller})
