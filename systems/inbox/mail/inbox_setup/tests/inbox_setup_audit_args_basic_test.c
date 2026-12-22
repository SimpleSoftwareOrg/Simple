#include <stdint.h>
#include <stdio.h>
#include <string.h>

#include "ctest/ctest.h"
#include "systems/inbox/mail/inbox_setup/tests/inbox_setup_bench.h"

static inbox_setup_bench inbox_setup_audit_args_basic_bench;
static char inbox_setup_audit_args_basic_reply[1024];

typedef struct inbox_setup_audit_args_basic_spec {
    uint16_t tool;
    uint8_t outcome;
    uint8_t reserved;
    const char *args_json;
    const char *want_text;
} inbox_setup_audit_args_basic_spec;

static bool inbox_setup_audit_args_basic_seed(void) {
    if (!inbox_setup_bench_open(&inbox_setup_audit_args_basic_bench)) return false;
    if (!inbox_setup_bench_seed_owner(&inbox_setup_audit_args_basic_bench, "owner-fake@example.invalid")) return false;
    if (!inbox_setup_bench_add_person(&inbox_setup_audit_args_basic_bench, 1, "Owner One",
                                      "owner-fake@example.invalid")) return false;
    return inbox_setup_bench_add_person(&inbox_setup_audit_args_basic_bench, 2, "Staff Two",
                                        "staff-fake@example.invalid");
}

static bool inbox_setup_audit_args_basic_call(uint16_t tool, const char *args) {
    inbox_setup_call_spec call = {.caller = 1, .person = 1, .tool = tool, .args_json = args};
    return inbox_setup_bench_call(&inbox_setup_audit_args_basic_bench, &call);
}

static void inbox_setup_audit_args_basic_check(ctest_t *test,
                                               const inbox_setup_audit_args_basic_spec *expected) {
    call_reply fixed;
    mail_setup_viewed viewed;
    uint64_t before = inbox_setup_audit_state_digest();
    CHECK(test, inbox_setup_audit_args_basic_call(expected->tool, expected->args_json));
    CHECK(test, inbox_setup_bench_last_reply(&fixed, inbox_setup_audit_args_basic_reply,
                                             sizeof inbox_setup_audit_args_basic_reply));
    CHECK_EQ_U64(test, fixed.is_error, 1);
    CHECK_EQ_STR(test, inbox_setup_audit_args_basic_reply, expected->want_text);
    CHECK_EQ_U64(test, inbox_setup_audit_output_total(), 2);
    CHECK(test, inbox_setup_bench_last_viewed(&viewed));
    CHECK_EQ_U64(test, viewed.outcome, expected->outcome);
    CHECK_EQ_U64(test, viewed.action, expected->tool - 10);
    CHECK_EQ_U64(test, viewed.person, 1);
    CHECK_EQ_U64(test, viewed.caller, 1);
    CHECK_EQ_U64(test, inbox_setup_bench_access_count(), 0);
    CHECK_EQ_U64(test, inbox_setup_bench_window_count(), 0);
    CHECK_EQ_U64(test, inbox_setup_bench_retention_count(), 0);
    CHECK_EQ_U64(test, inbox_setup_bench_erased_count(), 0);
    CHECK_EQ_U64(test, inbox_setup_bench_removed_count(), 0);
    CHECK_EQ_U64(test, inbox_setup_audit_state_digest(), before);
}

static void inbox_setup_audit_args_basic_expect_invalid(ctest_t *test, uint16_t tool, const char *args,
                                                        const char *want) {
    inbox_setup_audit_args_basic_spec expected = {.tool = tool, .outcome = MAIL_INBOX_AUDIT_INVALID,
        .args_json = args, .want_text = want};
    inbox_setup_audit_args_basic_check(test, &expected);
}

static void inbox_setup_audit_args_basic_expect_ok(ctest_t *test, uint16_t tool, const char *args,
                                                   const char *want) {
    call_reply fixed;
    mail_setup_viewed viewed;
    CHECK(test, inbox_setup_audit_args_basic_call(tool, args));
    CHECK(test, inbox_setup_bench_last_reply(&fixed, inbox_setup_audit_args_basic_reply,
                                             sizeof inbox_setup_audit_args_basic_reply));
    CHECK_EQ_U64(test, fixed.is_error, 0);
    CHECK_EQ_STR(test, inbox_setup_audit_args_basic_reply, want);
    CHECK(test, inbox_setup_bench_last_viewed(&viewed));
    CHECK_EQ_U64(test, viewed.outcome, MAIL_INBOX_AUDIT_ALLOWED);
    CHECK_EQ_U64(test, viewed.action, tool - 10);
}

static void inbox_setup_audit_t_settings_channel_wrong_type_refused(ctest_t *test) {
    CHECK(test, inbox_setup_audit_args_basic_seed());
    inbox_setup_audit_args_basic_expect_invalid(test, 11U, "{\"channel\":\"1\"}",
        "Refused: channel must be between 1 and 16.\n");
}

static void inbox_setup_audit_t_settings_channel_duplicate_refused(ctest_t *test) {
    CHECK(test, inbox_setup_audit_args_basic_seed());
    inbox_setup_audit_args_basic_expect_invalid(test, 11U, "{\"channel\":1,\"channel\":2}",
        "Invalid: malformed JSON arguments.\n");
}

static void inbox_setup_audit_t_settings_channel_zero_and_seventeen_refused(ctest_t *test) {
    CHECK(test, inbox_setup_audit_args_basic_seed());
    inbox_setup_audit_args_basic_expect_invalid(test, 11U, "{\"channel\":0}",
        "Refused: channel must be between 1 and 16.\n");
    inbox_setup_audit_args_basic_expect_invalid(test, 11U, "{\"channel\":17}",
        "Refused: channel must be between 1 and 16.\n");
}

static void inbox_setup_audit_t_settings_channel_bounds_accepted(ctest_t *test) {
    mail_setup_viewed viewed;
    uint64_t before;
    CHECK(test, inbox_setup_audit_args_basic_seed());
    before = inbox_setup_audit_state_digest();
    inbox_setup_audit_args_basic_expect_ok(test, 11U, "{\"channel\":1}",
        "{\"channel\":1,\"open_days\":30,\"closed_days\":7,\"answer_window_s\":0,\"grants\":0,\"erased\":0}\n");
    CHECK(test, inbox_setup_bench_last_viewed(&viewed));
    CHECK_EQ_U64(test, viewed.items, 0);
    CHECK_EQ_U64(test, inbox_setup_audit_output_total(), 2);
    inbox_setup_audit_args_basic_expect_ok(test, 11U, "{\"channel\":16}",
        "{\"channel\":16,\"open_days\":30,\"closed_days\":7,\"answer_window_s\":0,\"grants\":0,\"erased\":0}\n");
    CHECK_EQ_U64(test, inbox_setup_audit_state_digest(), before);
}

static void inbox_setup_audit_t_window_missing_channel_refused(ctest_t *test) {
    CHECK(test, inbox_setup_audit_args_basic_seed());
    inbox_setup_audit_args_basic_expect_invalid(test, 14U, "{\"window_s\":0}",
        "Refused: channel must be between 1 and 16.\n");
}

static void inbox_setup_audit_t_window_missing_window_s_refused(ctest_t *test) {
    CHECK(test, inbox_setup_audit_args_basic_seed());
    inbox_setup_audit_args_basic_expect_invalid(test, 14U, "{\"channel\":1}",
        "Refused: window_s must be between 0 and 31536000 seconds.\n");
}

static void inbox_setup_audit_t_window_wrong_type_refused(ctest_t *test) {
    CHECK(test, inbox_setup_audit_args_basic_seed());
    inbox_setup_audit_args_basic_expect_invalid(test, 14U, "{\"channel\":\"1\",\"window_s\":0}",
        "Refused: channel must be between 1 and 16.\n");
    inbox_setup_audit_args_basic_expect_invalid(test, 14U, "{\"channel\":1,\"window_s\":\"0\"}",
        "Refused: window_s must be between 0 and 31536000 seconds.\n");
}

static void inbox_setup_audit_t_window_channel_duplicate_refused(ctest_t *test) {
    CHECK(test, inbox_setup_audit_args_basic_seed());
    inbox_setup_audit_args_basic_expect_invalid(test, 14U, "{\"channel\":1,\"channel\":2,\"window_s\":0}",
        "Invalid: malformed JSON arguments.\n");
}

static void inbox_setup_audit_t_window_window_s_duplicate_refused(ctest_t *test) {
    CHECK(test, inbox_setup_audit_args_basic_seed());
    inbox_setup_audit_args_basic_expect_invalid(test, 14U, "{\"channel\":1,\"window_s\":0,\"window_s\":1}",
        "Invalid: malformed JSON arguments.\n");
}

static void inbox_setup_audit_t_window_channel_zero_and_seventeen_refused(ctest_t *test) {
    CHECK(test, inbox_setup_audit_args_basic_seed());
    inbox_setup_audit_args_basic_expect_invalid(test, 14U, "{\"channel\":0,\"window_s\":0}",
        "Refused: channel must be between 1 and 16.\n");
    inbox_setup_audit_args_basic_expect_invalid(test, 14U, "{\"channel\":17,\"window_s\":0}",
        "Refused: channel must be between 1 and 16.\n");
}

static void inbox_setup_audit_t_window_window_s_max_accepted(ctest_t *test) {
    mail_setup_viewed viewed;
    CHECK(test, inbox_setup_audit_args_basic_seed());
    inbox_setup_audit_args_basic_expect_ok(test, 14U, "{\"channel\":1,\"window_s\":31536000}",
                                           "Updated answer window.\n");
    CHECK(test, inbox_setup_bench_last_viewed(&viewed));
    CHECK_EQ_U64(test, viewed.items, 1);
    CHECK_EQ_U64(test, inbox_setup_bench_window_count(), 1);
    CHECK_EQ_U64(test, inbox_setup_audit_output_total(), 3);
    CHECK_EQ_U64(test, mail_replies_window_s(inbox_setup_bench_replies(), 1), 31536000);
}

static void inbox_setup_audit_t_window_window_s_one_past_refused(ctest_t *test) {
    CHECK(test, inbox_setup_audit_args_basic_seed());
    inbox_setup_audit_args_basic_expect_invalid(test, 14U, "{\"channel\":1,\"window_s\":31536001}",
        "Refused: window_s must be between 0 and 31536000 seconds.\n");
    CHECK_EQ_U64(test, mail_replies_window_s(inbox_setup_bench_replies(), 1), 0);
}

static void inbox_setup_audit_t_window_window_s_zero_and_negative_bounds(ctest_t *test) {
    uint64_t before;
    CHECK(test, inbox_setup_audit_args_basic_seed());
    before = inbox_setup_audit_state_digest();
    inbox_setup_audit_args_basic_expect_ok(test, 14U, "{\"channel\":1,\"window_s\":0}",
                                           "Updated answer window.\n");
    CHECK_EQ_U64(test, mail_replies_window_s(inbox_setup_bench_replies(), 1), 0);
    before = inbox_setup_audit_state_digest();
    inbox_setup_audit_args_basic_expect_invalid(test, 14U, "{\"channel\":1,\"window_s\":-1}",
        "Refused: window_s must be between 0 and 31536000 seconds.\n");
    CHECK_EQ_U64(test, inbox_setup_audit_state_digest(), before);
}

static void inbox_setup_audit_t_window_channel_bounds_accepted(ctest_t *test) {
    CHECK(test, inbox_setup_audit_args_basic_seed());
    inbox_setup_audit_args_basic_expect_ok(test, 14U, "{\"channel\":1,\"window_s\":11}",
                                           "Updated answer window.\n");
    CHECK_EQ_U64(test, mail_replies_window_s(inbox_setup_bench_replies(), 1), 11);
    inbox_setup_audit_args_basic_expect_ok(test, 14U, "{\"channel\":16,\"window_s\":22}",
                                           "Updated answer window.\n");
    CHECK_EQ_U64(test, mail_replies_window_s(inbox_setup_bench_replies(), 16), 22);
    CHECK_EQ_U64(test, inbox_setup_bench_window_count(), 1);
}

static void inbox_setup_audit_t_retention_missing_channel_refused(ctest_t *test) {
    CHECK(test, inbox_setup_audit_args_basic_seed());
    inbox_setup_audit_args_basic_expect_invalid(test, 15U, "{\"open_days\":30,\"closed_days\":7}",
        "Refused: channel must be between 1 and 16.\n");
}

static void inbox_setup_audit_t_retention_missing_open_days_refused(ctest_t *test) {
    CHECK(test, inbox_setup_audit_args_basic_seed());
    inbox_setup_audit_args_basic_expect_invalid(test, 15U, "{\"channel\":1,\"closed_days\":7}",
        "Refused: open_days must be between 1 and 30 days.\n");
}

static void inbox_setup_audit_t_retention_missing_closed_days_refused(ctest_t *test) {
    CHECK(test, inbox_setup_audit_args_basic_seed());
    inbox_setup_audit_args_basic_expect_invalid(test, 15U, "{\"channel\":1,\"open_days\":30}",
        "Refused: closed_days must be between 1 and 7 days.\n");
}

static void inbox_setup_audit_t_retention_channel_wrong_type_refused(ctest_t *test) {
    CHECK(test, inbox_setup_audit_args_basic_seed());
    inbox_setup_audit_args_basic_expect_invalid(test, 15U,
        "{\"channel\":\"1\",\"open_days\":30,\"closed_days\":7}",
        "Refused: channel must be between 1 and 16.\n");
}

static void inbox_setup_audit_t_retention_open_days_wrong_type_refused(ctest_t *test) {
    CHECK(test, inbox_setup_audit_args_basic_seed());
    inbox_setup_audit_args_basic_expect_invalid(test, 15U,
        "{\"channel\":1,\"open_days\":\"30\",\"closed_days\":7}",
        "Refused: open_days must be between 1 and 30 days.\n");
}

static void inbox_setup_audit_t_retention_closed_days_wrong_type_refused(ctest_t *test) {
    CHECK(test, inbox_setup_audit_args_basic_seed());
    inbox_setup_audit_args_basic_expect_invalid(test, 15U,
        "{\"channel\":1,\"open_days\":30,\"closed_days\":\"7\"}",
        "Refused: closed_days must be between 1 and 7 days.\n");
}

static void inbox_setup_audit_t_retention_channel_duplicate_refused(ctest_t *test) {
    CHECK(test, inbox_setup_audit_args_basic_seed());
    inbox_setup_audit_args_basic_expect_invalid(test, 15U,
        "{\"channel\":1,\"channel\":2,\"open_days\":30,\"closed_days\":7}",
        "Invalid: malformed JSON arguments.\n");
}

static void inbox_setup_audit_t_retention_open_days_duplicate_refused(ctest_t *test) {
    CHECK(test, inbox_setup_audit_args_basic_seed());
    inbox_setup_audit_args_basic_expect_invalid(test, 15U,
        "{\"channel\":1,\"open_days\":30,\"open_days\":29,\"closed_days\":7}",
        "Invalid: malformed JSON arguments.\n");
}

static void inbox_setup_audit_t_retention_closed_days_duplicate_refused(ctest_t *test) {
    CHECK(test, inbox_setup_audit_args_basic_seed());
    inbox_setup_audit_args_basic_expect_invalid(test, 15U,
        "{\"channel\":1,\"open_days\":30,\"closed_days\":7,\"closed_days\":6}",
        "Invalid: malformed JSON arguments.\n");
}

static void inbox_setup_audit_t_retention_channel_zero_and_seventeen_refused(ctest_t *test) {
    CHECK(test, inbox_setup_audit_args_basic_seed());
    inbox_setup_audit_args_basic_expect_invalid(test, 15U,
        "{\"channel\":0,\"open_days\":30,\"closed_days\":7}",
        "Refused: channel must be between 1 and 16.\n");
    inbox_setup_audit_args_basic_expect_invalid(test, 15U,
        "{\"channel\":17,\"open_days\":30,\"closed_days\":7}",
        "Refused: channel must be between 1 and 16.\n");
}

static void inbox_setup_audit_t_retention_open_days_bounds_refused(ctest_t *test) {
    CHECK(test, inbox_setup_audit_args_basic_seed());
    inbox_setup_audit_args_basic_expect_invalid(test, 15U,
        "{\"channel\":1,\"open_days\":0,\"closed_days\":7}",
        "Refused: open_days must be between 1 and 30 days.\n");
    inbox_setup_audit_args_basic_expect_invalid(test, 15U,
        "{\"channel\":1,\"open_days\":31,\"closed_days\":7}",
        "Refused: open_days must be between 1 and 30 days.\n");
}

static void inbox_setup_audit_t_retention_closed_days_bounds_refused(ctest_t *test) {
    CHECK(test, inbox_setup_audit_args_basic_seed());
    inbox_setup_audit_args_basic_expect_invalid(test, 15U,
        "{\"channel\":1,\"open_days\":30,\"closed_days\":0}",
        "Refused: closed_days must be between 1 and 7 days.\n");
    inbox_setup_audit_args_basic_expect_invalid(test, 15U,
        "{\"channel\":1,\"open_days\":30,\"closed_days\":8}",
        "Refused: closed_days must be between 1 and 7 days.\n");
}

static void inbox_setup_audit_t_retention_bounds_accepted(ctest_t *test) {
    const mail_messages_book *messages;
    mail_setup_viewed viewed;
    CHECK(test, inbox_setup_audit_args_basic_seed());
    inbox_setup_audit_args_basic_expect_ok(test, 15U,
        "{\"channel\":1,\"open_days\":1,\"closed_days\":1}", "Updated retention setting.\n");
    CHECK(test, inbox_setup_bench_last_viewed(&viewed));
    CHECK_EQ_U64(test, viewed.items, 1);
    CHECK_EQ_U64(test, inbox_setup_bench_retention_count(), 1);
    CHECK_EQ_U64(test, inbox_setup_audit_output_total(), 3);
    messages = inbox_setup_bench_messages();
    CHECK_EQ_U64(test, messages->retention[0].configured, 1);
    CHECK_EQ_U64(test, messages->retention[0].open_days, 1);
    CHECK_EQ_U64(test, messages->retention[0].closed_days, 1);
    inbox_setup_audit_args_basic_expect_ok(test, 15U,
        "{\"channel\":16,\"open_days\":30,\"closed_days\":7}", "Updated retention setting.\n");
    messages = inbox_setup_bench_messages();
    CHECK_EQ_U64(test, messages->retention[15].configured, 1);
    CHECK_EQ_U64(test, messages->retention[15].open_days, 30);
    CHECK_EQ_U64(test, messages->retention[15].closed_days, 7);
}

static void inbox_setup_audit_t_refused_calls_leave_settings_unchanged(ctest_t *test) {
    const mail_messages_book *messages;
    const inbox_view_access_book *access;
    CHECK(test, inbox_setup_audit_args_basic_seed());
    inbox_setup_audit_args_basic_expect_ok(test, 14U, "{\"channel\":1,\"window_s\":123}",
                                           "Updated answer window.\n");
    inbox_setup_audit_args_basic_expect_ok(test, 15U, "{\"channel\":1,\"open_days\":14,\"closed_days\":3}",
                                           "Updated retention setting.\n");
    inbox_setup_audit_args_basic_expect_ok(test, 12U, "{\"person\":2}", "Granted responder access.\n");
    inbox_setup_audit_args_basic_expect_invalid(test, 11U, "{\"channel\":0}",
        "Refused: channel must be between 1 and 16.\n");
    inbox_setup_audit_args_basic_expect_invalid(test, 12U, "{\"person\":0}",
        "Refused: invalid grant argument.\n");
    inbox_setup_audit_args_basic_expect_invalid(test, 13U, "{\"person\":0}",
        "Refused: invalid revoke argument.\n");
    inbox_setup_audit_args_basic_expect_invalid(test, 14U, "{\"channel\":1,\"window_s\":31536001}",
        "Refused: window_s must be between 0 and 31536000 seconds.\n");
    inbox_setup_audit_args_basic_expect_invalid(test, 15U, "{\"channel\":1,\"open_days\":31,\"closed_days\":7}",
        "Refused: open_days must be between 1 and 30 days.\n");
    inbox_setup_audit_args_basic_expect_invalid(test, 16U,
        "{\"thread_id\":\"11111111111111111111111111111111\",\"confirm\":\"bad\"}",
        "Refused: confirm must match 'erase thread <thread_id>'.\n");
    CHECK_EQ_U64(test, mail_replies_window_s(inbox_setup_bench_replies(), 1), 123);
    messages = inbox_setup_bench_messages();
    CHECK_EQ_U64(test, messages->retention[0].configured, 1);
    CHECK_EQ_U64(test, messages->retention[0].open_days, 14);
    CHECK_EQ_U64(test, messages->retention[0].closed_days, 3);
    access = inbox_setup_bench_access();
    CHECK_EQ_U64(test, access->grant_count, 1);
}

CTEST_SUITE("inbox_setup_audit_args_basic",
            {"settings_channel_wrong_type_refused", inbox_setup_audit_t_settings_channel_wrong_type_refused},
            {"settings_channel_duplicate_refused", inbox_setup_audit_t_settings_channel_duplicate_refused},
            {"settings_channel_zero_and_seventeen_refused",
             inbox_setup_audit_t_settings_channel_zero_and_seventeen_refused},
            {"settings_channel_bounds_accepted", inbox_setup_audit_t_settings_channel_bounds_accepted},
            {"window_missing_channel_refused", inbox_setup_audit_t_window_missing_channel_refused},
            {"window_missing_window_s_refused", inbox_setup_audit_t_window_missing_window_s_refused},
            {"window_wrong_type_refused", inbox_setup_audit_t_window_wrong_type_refused},
            {"window_channel_duplicate_refused", inbox_setup_audit_t_window_channel_duplicate_refused},
            {"window_window_s_duplicate_refused", inbox_setup_audit_t_window_window_s_duplicate_refused},
            {"window_channel_zero_and_seventeen_refused", inbox_setup_audit_t_window_channel_zero_and_seventeen_refused},
            {"window_window_s_max_accepted", inbox_setup_audit_t_window_window_s_max_accepted},
            {"window_window_s_one_past_refused", inbox_setup_audit_t_window_window_s_one_past_refused},
            {"window_window_s_zero_and_negative_bounds", inbox_setup_audit_t_window_window_s_zero_and_negative_bounds},
            {"window_channel_bounds_accepted", inbox_setup_audit_t_window_channel_bounds_accepted},
            {"retention_missing_channel_refused", inbox_setup_audit_t_retention_missing_channel_refused},
            {"retention_missing_open_days_refused", inbox_setup_audit_t_retention_missing_open_days_refused},
            {"retention_missing_closed_days_refused", inbox_setup_audit_t_retention_missing_closed_days_refused},
            {"retention_channel_wrong_type_refused", inbox_setup_audit_t_retention_channel_wrong_type_refused},
            {"retention_open_days_wrong_type_refused", inbox_setup_audit_t_retention_open_days_wrong_type_refused},
            {"retention_closed_days_wrong_type_refused", inbox_setup_audit_t_retention_closed_days_wrong_type_refused},
            {"retention_channel_duplicate_refused", inbox_setup_audit_t_retention_channel_duplicate_refused},
            {"retention_open_days_duplicate_refused", inbox_setup_audit_t_retention_open_days_duplicate_refused},
            {"retention_closed_days_duplicate_refused", inbox_setup_audit_t_retention_closed_days_duplicate_refused},
            {"retention_channel_zero_and_seventeen_refused", inbox_setup_audit_t_retention_channel_zero_and_seventeen_refused},
            {"retention_open_days_bounds_refused", inbox_setup_audit_t_retention_open_days_bounds_refused},
            {"retention_closed_days_bounds_refused", inbox_setup_audit_t_retention_closed_days_bounds_refused},
            {"retention_bounds_accepted", inbox_setup_audit_t_retention_bounds_accepted},
            {"refused_calls_leave_settings_unchanged", inbox_setup_audit_t_refused_calls_leave_settings_unchanged})
