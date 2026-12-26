#include <string.h>

#include "ctest/ctest.h"
#include "lib/mod/clock/catalog/clock_catalog.h"
#include "systems/inbox/mail/inbox_view/tests/inbox_view_bench.h"

static const int64_t inbox_view_verdict_day_us = 86400000000LL;

static inbox_view_bench inbox_view_verdict_b;

static bool inbox_view_verdict_seed(void) {
    if (!inbox_view_bench_open(&inbox_view_verdict_b)) return false;
    if (!inbox_view_bench_seed_owner(&inbox_view_verdict_b, "owner-fake@example.invalid")) return false;
    if (!inbox_view_bench_add_person(&inbox_view_verdict_b, 1, "Owner", "owner-fake@example.invalid")) return false;
    return inbox_view_bench_add_person(&inbox_view_verdict_b, 2, "Staff", "staff-fake@example.invalid");
}

static bool inbox_view_verdict_seed_message(uint8_t channel, uint8_t tag, uint8_t thread_id[MAIL_ID_BYTES]) {
    uint8_t thread_key[MAIL_HASH_BYTES];
    if (!inbox_view_bench_receive_msg(&inbox_view_verdict_b, channel, tag, 24)) return false;
    memset(thread_key, tag, sizeof thread_key);
    return mail_messages_derive_thread_id(channel, thread_key, thread_id);
}

static inbox_view_verdict_query inbox_view_verdict_query_of(const inbox_view_caller *caller,
                                                            const uint8_t *thread_id) {
    inbox_view_verdict_query query = {.messages = inbox_view_bench_messages(&inbox_view_verdict_b),
                                      .access = inbox_view_bench_access(&inbox_view_verdict_b),
                                      .caller = caller, .thread_id = thread_id,
                                      .now_utc = 1769940000};
    return query;
}

static void t_inbox_view_verdict_null_query_refused(ctest_t *test) {
    CHECK_EQ_U64(test, inbox_view_thread_verdict_at(NULL), 2);
}

static void t_inbox_view_verdict_null_fields_refused(ctest_t *test) {
    uint8_t thread_id[MAIL_ID_BYTES] = {0};
    inbox_view_caller caller = {.person = 1, .caller_class = CALL_CALLER_PERSON,
                                .role = INBOX_VIEW_ROLE_OWNER, .active = true};
    inbox_view_verdict_query base;
    inbox_view_verdict_query query;
    CHECK(test, inbox_view_bench_open(&inbox_view_verdict_b));
    base = inbox_view_verdict_query_of(&caller, thread_id);
    query = base;
    query.messages = NULL;
    CHECK_EQ_U64(test, inbox_view_thread_verdict_at(&query), 2);
    query = base;
    query.access = NULL;
    CHECK_EQ_U64(test, inbox_view_thread_verdict_at(&query), 2);
    query = base;
    query.caller = NULL;
    CHECK_EQ_U64(test, inbox_view_thread_verdict_at(&query), 2);
    query = base;
    query.thread_id = NULL;
    CHECK_EQ_U64(test, inbox_view_thread_verdict_at(&query), 2);
}

static void t_inbox_view_verdict_non_person_caller_refused(ctest_t *test) {
    uint8_t thread_id[MAIL_ID_BYTES] = {0};
    inbox_view_caller caller = {.person = 1, .role = INBOX_VIEW_ROLE_OWNER, .active = true};
    CHECK(test, inbox_view_bench_open(&inbox_view_verdict_b));
    for (uint8_t caller_class = 2; caller_class <= 5; caller_class++) {
        inbox_view_verdict_query query = inbox_view_verdict_query_of(&caller, thread_id);
        caller.caller_class = caller_class;
        CHECK_EQ_U64(test, inbox_view_thread_verdict_at(&query), 2);
    }
}

static void t_inbox_view_verdict_inactive_caller_refused(ctest_t *test) {
    uint8_t thread_id[MAIL_ID_BYTES] = {0};
    inbox_view_caller caller = {.person = 1, .caller_class = CALL_CALLER_PERSON,
                                .role = INBOX_VIEW_ROLE_OWNER, .active = false};
    inbox_view_verdict_query query;
    CHECK(test, inbox_view_bench_open(&inbox_view_verdict_b));
    query = inbox_view_verdict_query_of(&caller, thread_id);
    CHECK_EQ_U64(test, inbox_view_thread_verdict_at(&query), 2);
}

static void t_inbox_view_verdict_person_zero_refused(ctest_t *test) {
    uint8_t thread_id[MAIL_ID_BYTES] = {0};
    inbox_view_caller caller = {.person = 0, .caller_class = CALL_CALLER_PERSON,
                                .role = INBOX_VIEW_ROLE_OWNER, .active = true};
    inbox_view_verdict_query query;
    CHECK(test, inbox_view_bench_open(&inbox_view_verdict_b));
    query = inbox_view_verdict_query_of(&caller, thread_id);
    CHECK_EQ_U64(test, inbox_view_thread_verdict_at(&query), 2);
}

static void t_inbox_view_verdict_staff_without_grant_refused(ctest_t *test) {
    uint8_t thread_id[MAIL_ID_BYTES];
    call_ticket ticket = {.person = 2, .caller = CALL_CALLER_PERSON};
    inbox_view_caller caller;
    inbox_view_verdict_query query;
    CHECK(test, inbox_view_verdict_seed());
    CHECK(test, inbox_view_verdict_seed_message(1, 0x71, thread_id));
    caller = inbox_view_caller_of(inbox_view_bench_roles(&inbox_view_verdict_b), &ticket);
    CHECK_EQ_U64(test, caller.role, 1);
    query = inbox_view_verdict_query_of(&caller, thread_id);
    CHECK_EQ_U64(test, inbox_view_thread_verdict_at(&query), 2);
    CHECK_EQ_U64(test, inbox_view_thread_verdict(inbox_view_bench_messages(&inbox_view_verdict_b),
                                                 inbox_view_bench_access(&inbox_view_verdict_b), &caller, thread_id), 2);
}

static void t_inbox_view_verdict_staff_with_grant_allowed(ctest_t *test) {
    uint8_t thread_id[MAIL_ID_BYTES];
    call_ticket ticket = {.person = 2, .caller = CALL_CALLER_PERSON};
    mail_access_set grant = {.end_utc = 0, .person = 2, .enabled = 1};
    inbox_view_caller caller;
    inbox_view_verdict_query query;
    CHECK(test, inbox_view_verdict_seed());
    CHECK(test, inbox_view_verdict_seed_message(1, 0x72, thread_id));
    memcpy(grant.thread_id, thread_id, MAIL_ID_BYTES);
    CHECK(test, inbox_view_bench_step(&inbox_view_verdict_b, MAIL_ACCESS_SET, &grant, sizeof grant));
    caller = inbox_view_caller_of(inbox_view_bench_roles(&inbox_view_verdict_b), &ticket);
    query = inbox_view_verdict_query_of(&caller, thread_id);
    CHECK_EQ_U64(test, inbox_view_thread_verdict_at(&query), 1);
}

static void t_inbox_view_verdict_missing_thread_not_found(ctest_t *test) {
    uint8_t thread_id[MAIL_ID_BYTES] = {0};
    call_ticket ticket = {.person = 1, .caller = CALL_CALLER_PERSON};
    inbox_view_caller caller;
    inbox_view_verdict_query query;
    CHECK(test, inbox_view_verdict_seed());
    caller = inbox_view_caller_of(inbox_view_bench_roles(&inbox_view_verdict_b), &ticket);
    query = inbox_view_verdict_query_of(&caller, thread_id);
    CHECK_EQ_U64(test, inbox_view_thread_verdict_at(&query), 3);
    CHECK_EQ_U64(test, inbox_view_thread_verdict(inbox_view_bench_messages(&inbox_view_verdict_b),
                                                 inbox_view_bench_access(&inbox_view_verdict_b), &caller, thread_id), 3);
}

static void t_inbox_view_verdict_expired_thread_not_found(ctest_t *test) {
    uint8_t thread_id[MAIL_ID_BYTES];
    call_ticket ticket = {.person = 1, .caller = CALL_CALLER_PERSON};
    clock_tick tick;
    inbox_view_caller caller;
    inbox_view_verdict_query query;
    CHECK(test, inbox_view_verdict_seed());
    CHECK(test, inbox_view_verdict_seed_message(1, 0x73, thread_id));
    inbox_view_verdict_b.time_us += (int64_t)31 * inbox_view_verdict_day_us;
    tick = (clock_tick){.at_s = (uint32_t)(inbox_view_verdict_b.time_us / 1000000LL),
                        .asked_s = (uint32_t)(inbox_view_verdict_b.time_us / 1000000LL)};
    CHECK(test, inbox_view_bench_step(&inbox_view_verdict_b, MAIL_CLOCK_TICK, &tick, sizeof tick));
    CHECK(test, inbox_view_thread_expired(inbox_view_bench_messages(&inbox_view_verdict_b), thread_id));
    caller = inbox_view_caller_of(inbox_view_bench_roles(&inbox_view_verdict_b), &ticket);
    query = inbox_view_verdict_query_of(&caller, thread_id);
    CHECK_EQ_U64(test, inbox_view_thread_verdict_at(&query), 3);
}

static void t_inbox_view_caller_of_null_arguments_returns_none(ctest_t *test) {
    call_ticket ticket = {.person = 1, .caller = CALL_CALLER_PERSON};
    inbox_view_caller caller;
    CHECK(test, inbox_view_bench_open(&inbox_view_verdict_b));
    caller = inbox_view_caller_of(NULL, &ticket);
    CHECK_EQ_U64(test, caller.role, 0);
    CHECK(test, !caller.active);
    caller = inbox_view_caller_of(inbox_view_bench_roles(&inbox_view_verdict_b), NULL);
    CHECK_EQ_U64(test, caller.role, 0);
    CHECK(test, !caller.active);
}

static void t_inbox_view_caller_of_person_out_of_range_returns_none(ctest_t *test) {
    call_ticket ticket = {.person = 0, .caller = CALL_CALLER_PERSON};
    inbox_view_caller caller;
    CHECK(test, inbox_view_bench_open(&inbox_view_verdict_b));
    caller = inbox_view_caller_of(inbox_view_bench_roles(&inbox_view_verdict_b), &ticket);
    CHECK_EQ_U64(test, caller.role, 0);
    CHECK(test, !caller.active);
    ticket.person = 129;
    caller = inbox_view_caller_of(inbox_view_bench_roles(&inbox_view_verdict_b), &ticket);
    CHECK_EQ_U64(test, caller.role, 0);
    CHECK(test, !caller.active);
}

static void t_inbox_view_caller_of_unknown_person_returns_none(ctest_t *test) {
    call_ticket ticket = {.person = 5, .caller = CALL_CALLER_PERSON};
    inbox_view_caller caller;
    CHECK(test, inbox_view_bench_open(&inbox_view_verdict_b));
    caller = inbox_view_caller_of(inbox_view_bench_roles(&inbox_view_verdict_b), &ticket);
    CHECK_EQ_U64(test, caller.role, 0);
    CHECK(test, !caller.active);
}

static void t_inbox_view_has_grant_null_access_and_zero_person_refused(ctest_t *test) {
    uint8_t thread_id[MAIL_ID_BYTES] = {0};
    CHECK(test, inbox_view_bench_open(&inbox_view_verdict_b));
    CHECK(test, !inbox_view_has_grant(NULL, 2, thread_id, 100));
    CHECK(test, !inbox_view_has_grant(inbox_view_bench_access(&inbox_view_verdict_b), 0, thread_id, 100));
}

static void t_inbox_view_thread_erased_null_arguments_false(ctest_t *test) {
    uint8_t thread_id[MAIL_ID_BYTES] = {0};
    CHECK(test, inbox_view_bench_open(&inbox_view_verdict_b));
    CHECK(test, !inbox_view_thread_erased(NULL, thread_id));
    CHECK(test, !inbox_view_thread_erased(inbox_view_bench_access(&inbox_view_verdict_b), NULL));
}

static void t_inbox_view_thread_expired_null_arguments_false(ctest_t *test) {
    uint8_t thread_id[MAIL_ID_BYTES] = {0};
    CHECK(test, inbox_view_bench_open(&inbox_view_verdict_b));
    CHECK(test, !inbox_view_thread_expired(NULL, thread_id));
    CHECK(test, !inbox_view_thread_expired(inbox_view_bench_messages(&inbox_view_verdict_b), NULL));
}

static void t_inbox_view_thread_waiting_null_arguments_false(ctest_t *test) {
    uint8_t thread_id[MAIL_ID_BYTES] = {0};
    inbox_view_wait_span span = {0};
    CHECK(test, inbox_view_bench_open(&inbox_view_verdict_b));
    CHECK(test, !inbox_view_thread_waiting(NULL, thread_id, &span));
    CHECK(test, !inbox_view_thread_waiting(inbox_view_bench_messages(&inbox_view_verdict_b), NULL, &span));
}

static void t_inbox_view_audit_null_arguments_refused(ctest_t *test) {
    inbox_view_audit_row row;
    inbox_view_audit_filter filter;
    const inbox_view_audit_book *audit;
    memset(&row, 0, sizeof row);
    memset(&filter, 0, sizeof filter);
    CHECK(test, inbox_view_bench_open(&inbox_view_verdict_b));
    audit = inbox_view_bench_audit(&inbox_view_verdict_b);
    CHECK_EQ_U64(test, inbox_view_audit_held(NULL, false), 0);
    CHECK(test, inbox_view_audit_newest(NULL, false, 0) == NULL);
    CHECK(test, inbox_view_audit_newest(audit, false, 0) == NULL);
    CHECK(test, !inbox_view_audit_matches(NULL, &filter));
    CHECK(test, !inbox_view_audit_matches(&row, NULL));
}

static void t_inbox_view_unknown_action_and_outcome_names(ctest_t *test) {
    CHECK_EQ_STR(test, inbox_view_action_name(12), "unknown");
    CHECK_EQ_STR(test, inbox_view_action_name(255), "unknown");
    CHECK_EQ_STR(test, inbox_view_outcome_name(5), "unknown");
}

static void t_inbox_view_audit_day_extreme_inputs_current_values(ctest_t *test) {
    CHECK_EQ_I64(test, inbox_view_audit_day(INT64_MAX), 106751991);
    CHECK_EQ_I64(test, inbox_view_audit_day(INT64_MIN), -106751992);
    CHECK_EQ_I64(test, inbox_view_audit_day(-1), -1);
    CHECK_EQ_I64(test, inbox_view_audit_day(0), 0);
}

CTEST_SUITE("inbox_view_verdict_refusal",
            {"inbox_view_verdict_null_query_refused", t_inbox_view_verdict_null_query_refused},
            {"inbox_view_verdict_null_fields_refused", t_inbox_view_verdict_null_fields_refused},
            {"inbox_view_verdict_non_person_caller_refused", t_inbox_view_verdict_non_person_caller_refused},
            {"inbox_view_verdict_inactive_caller_refused", t_inbox_view_verdict_inactive_caller_refused},
            {"inbox_view_verdict_person_zero_refused", t_inbox_view_verdict_person_zero_refused},
            {"inbox_view_verdict_staff_without_grant_refused",
             t_inbox_view_verdict_staff_without_grant_refused},
            {"inbox_view_verdict_staff_with_grant_allowed", t_inbox_view_verdict_staff_with_grant_allowed},
            {"inbox_view_verdict_missing_thread_not_found", t_inbox_view_verdict_missing_thread_not_found},
            {"inbox_view_verdict_expired_thread_not_found", t_inbox_view_verdict_expired_thread_not_found},
            {"inbox_view_caller_of_null_arguments_returns_none",
             t_inbox_view_caller_of_null_arguments_returns_none},
            {"inbox_view_caller_of_person_out_of_range_returns_none",
             t_inbox_view_caller_of_person_out_of_range_returns_none},
            {"inbox_view_caller_of_unknown_person_returns_none",
             t_inbox_view_caller_of_unknown_person_returns_none},
            {"inbox_view_has_grant_null_access_and_zero_person_refused",
             t_inbox_view_has_grant_null_access_and_zero_person_refused},
            {"inbox_view_thread_erased_null_arguments_false",
             t_inbox_view_thread_erased_null_arguments_false},
            {"inbox_view_thread_expired_null_arguments_false",
             t_inbox_view_thread_expired_null_arguments_false},
            {"inbox_view_thread_waiting_null_arguments_false",
             t_inbox_view_thread_waiting_null_arguments_false},
            {"inbox_view_audit_null_arguments_refused", t_inbox_view_audit_null_arguments_refused},
            {"inbox_view_unknown_action_and_outcome_names",
             t_inbox_view_unknown_action_and_outcome_names},
            {"inbox_view_audit_day_extreme_inputs_current_values",
             t_inbox_view_audit_day_extreme_inputs_current_values})
