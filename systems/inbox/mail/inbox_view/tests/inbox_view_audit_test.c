#include <string.h>

#include "ctest/ctest.h"
#include "systems/inbox/mail/inbox_view/tests/inbox_view_bench.h"

static inbox_view_bench inbox_view_audit_b;

static void t_inbox_view_audit_windows_split_and_64_cap(ctest_t *test) {
    mail_inbox_viewed allowed = {.conn = 1, .person = 1, .items = 2, .action = 1, .outcome = 1, .caller = 1};
    mail_inbox_viewed refused = {.conn = 2, .person = 2, .items = 0, .action = 2, .outcome = 2, .caller = 1};
    const inbox_view_audit_book *audit;
    const inbox_view_audit_row *rest;
    memset(refused.thread_id, 0x33, MAIL_ID_BYTES);
    CHECK(test, inbox_view_bench_open(&inbox_view_audit_b));
    CHECK_EQ_U64(test, INBOX_VIEW_AUDIT_ALLOWED_CAP, 2048);
    CHECK_EQ_U64(test, INBOX_VIEW_AUDIT_REFUSED_CAP, 2048);
    CHECK_EQ_U64(test, INBOX_VIEW_AUDIT_SINGLE_ROWS, 64);
    CHECK(test, inbox_view_bench_step(&inbox_view_audit_b, MAIL_INBOX_VIEWED, &allowed, sizeof allowed));
    for (uint32_t index = 0; index < 70; index++) {
        inbox_view_audit_b.time_us += 1000;
        CHECK(test, inbox_view_bench_step(&inbox_view_audit_b, MAIL_INBOX_VIEWED, &refused, sizeof refused));
    }
    audit = inbox_view_bench_audit(&inbox_view_audit_b);
    CHECK_EQ_U64(test, inbox_view_audit_held(audit, false), 1);
    CHECK_EQ_U64(test, inbox_view_audit_held(audit, true), 65);
    rest = inbox_view_audit_newest(audit, true, 0);
    CHECK(test, rest != NULL);
    CHECK_EQ_U64(test, rest->rest, 1);
    CHECK_EQ_U64(test, rest->calls, 6);
    CHECK_EQ_U64(test, rest->action, 0);
    CHECK_EQ_U64(test, rest->thread_id[0], 0);
}

static void t_inbox_view_audit_next_day_starts_fresh_rows(ctest_t *test) {
    mail_inbox_viewed refused = {.conn = 3, .person = 2, .action = 2, .outcome = 2, .caller = 1};
    const inbox_view_audit_book *audit;
    CHECK(test, inbox_view_bench_open(&inbox_view_audit_b));
    for (uint32_t index = 0; index < 66; index++) {
        CHECK(test, inbox_view_bench_step(&inbox_view_audit_b, MAIL_INBOX_VIEWED, &refused, sizeof refused));
    }
    inbox_view_audit_b.time_us += 86400000000LL;
    CHECK(test, inbox_view_bench_step(&inbox_view_audit_b, MAIL_INBOX_VIEWED, &refused, sizeof refused));
    audit = inbox_view_bench_audit(&inbox_view_audit_b);
    CHECK_EQ_U64(test, inbox_view_audit_held(audit, true), 66);
    CHECK_EQ_U64(test, inbox_view_audit_newest(audit, true, 0)->rest, 0);
    CHECK_EQ_U64(test, inbox_view_audit_newest(audit, true, 1)->calls, 2);
}

static void t_inbox_view_audit_cap_is_per_person_and_day(ctest_t *test) {
    mail_inbox_viewed refused = {.conn = 4, .person = 3, .action = 2, .outcome = 2, .caller = 1};
    const inbox_view_audit_book *audit;
    const inbox_view_audit_row *folded;
    CHECK(test, inbox_view_bench_open(&inbox_view_audit_b));
    for (uint32_t index = 0; index < 64; index++) {
        CHECK(test, inbox_view_bench_step(&inbox_view_audit_b, MAIL_INBOX_VIEWED, &refused, sizeof refused));
    }
    refused.caller = 2;
    CHECK(test, inbox_view_bench_step(&inbox_view_audit_b, MAIL_INBOX_VIEWED, &refused, sizeof refused));
    audit = inbox_view_bench_audit(&inbox_view_audit_b);
    CHECK_EQ_U64(test, inbox_view_audit_held(audit, true), 65);
    folded = inbox_view_audit_newest(audit, true, 0);
    CHECK(test, folded != NULL);
    CHECK_EQ_U64(test, folded->rest, 1);
    CHECK_EQ_U64(test, folded->calls, 1);
    CHECK_EQ_U64(test, folded->caller, 2);
}

static void t_inbox_view_audit_refusal_flood_never_evicts_allowed(ctest_t *test) {
    mail_inbox_viewed allowed = {.conn = 1, .person = 1, .items = 1, .action = 1, .outcome = 1, .caller = 1};
    mail_inbox_viewed refused = {.conn = 2, .person = 5, .action = 2, .outcome = 2, .caller = 1};
    const inbox_view_audit_book *audit;
    CHECK(test, inbox_view_bench_open(&inbox_view_audit_b));
    CHECK(test, inbox_view_bench_step(&inbox_view_audit_b, MAIL_INBOX_VIEWED, &allowed, sizeof allowed));
    for (uint32_t index = 0; index < 2100; index++) {
        refused.person = 10 + (index % 100);
        CHECK(test, inbox_view_bench_step(&inbox_view_audit_b, MAIL_INBOX_VIEWED, &refused, sizeof refused));
    }
    audit = inbox_view_bench_audit(&inbox_view_audit_b);
    CHECK_EQ_U64(test, inbox_view_audit_held(audit, false), 1);
    CHECK_EQ_U64(test, inbox_view_audit_held(audit, true), 2048);
    CHECK_EQ_U64(test, audit->refused_older, 52);
    CHECK_EQ_U64(test, audit->allowed_older, 0);
}

CTEST_SUITE("inbox_view_audit",
            {"inbox_view_audit_windows_split_and_64_cap", t_inbox_view_audit_windows_split_and_64_cap},
            {"inbox_view_audit_next_day_starts_fresh_rows", t_inbox_view_audit_next_day_starts_fresh_rows},
            {"inbox_view_audit_cap_is_per_person_and_day", t_inbox_view_audit_cap_is_per_person_and_day},
            {"inbox_view_audit_refusal_flood_never_evicts_allowed",
             t_inbox_view_audit_refusal_flood_never_evicts_allowed})
