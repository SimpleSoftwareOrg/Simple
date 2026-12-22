#include <stdint.h>
#include <stdio.h>
#include <string.h>

#include "ctest/ctest.h"
#include "systems/inbox/mail/inbox_setup/tests/inbox_setup_bench.h"

static inbox_setup_bench inbox_setup_audit_args_access_bench;
static char inbox_setup_audit_args_access_reply[512];

typedef struct inbox_setup_audit_args_access_spec {
    uint16_t tool;
    uint8_t outcome;
    uint8_t reserved;
    const char *args_json;
    const char *want_text;
} inbox_setup_audit_args_access_spec;

static bool inbox_setup_audit_args_access_seed(void) {
    if (!inbox_setup_bench_open(&inbox_setup_audit_args_access_bench)) return false;
    if (!inbox_setup_bench_seed_owner(&inbox_setup_audit_args_access_bench, "owner-fake@example.invalid")) return false;
    if (!inbox_setup_bench_add_person(&inbox_setup_audit_args_access_bench, 1, "Owner One",
                                      "owner-fake@example.invalid")) return false;
    if (!inbox_setup_bench_add_person(&inbox_setup_audit_args_access_bench, 2, "Staff Two",
                                      "staff-fake@example.invalid")) return false;
    if (!inbox_setup_bench_add_person(&inbox_setup_audit_args_access_bench, 3, "Gone Three",
                                      "gone-fake@example.invalid")) return false;
    return inbox_setup_bench_remove_person(&inbox_setup_audit_args_access_bench, 3);
}

static bool inbox_setup_audit_args_access_call(uint16_t tool, const char *args) {
    inbox_setup_call_spec call = {.caller = 1, .person = 1, .tool = tool, .args_json = args};
    return inbox_setup_bench_call(&inbox_setup_audit_args_access_bench, &call);
}

static void inbox_setup_audit_args_access_check(ctest_t *test,
                                                const inbox_setup_audit_args_access_spec *expected) {
    call_reply fixed;
    mail_setup_viewed viewed;
    uint64_t before = inbox_setup_audit_state_digest();
    CHECK(test, inbox_setup_audit_args_access_call(expected->tool, expected->args_json));
    CHECK(test, inbox_setup_bench_last_reply(&fixed, inbox_setup_audit_args_access_reply,
                                             sizeof inbox_setup_audit_args_access_reply));
    CHECK_EQ_U64(test, fixed.is_error, 1);
    CHECK_EQ_STR(test, inbox_setup_audit_args_access_reply, expected->want_text);
    CHECK_EQ_U64(test, inbox_setup_audit_output_total(), 2);
    CHECK(test, inbox_setup_bench_last_viewed(&viewed));
    CHECK_EQ_U64(test, viewed.outcome, expected->outcome);
    CHECK_EQ_U64(test, viewed.action, expected->tool - 10);
    CHECK_EQ_U64(test, viewed.person, 1);
    CHECK_EQ_U64(test, viewed.caller, 1);
    CHECK_EQ_U64(test, inbox_setup_bench_access_count(), 0);
    CHECK_EQ_U64(test, inbox_setup_bench_erased_count(), 0);
    CHECK_EQ_U64(test, inbox_setup_audit_state_digest(), before);
}

static void inbox_setup_audit_args_access_expect_invalid(ctest_t *test, uint16_t tool, const char *args,
                                                         const char *want) {
    inbox_setup_audit_args_access_spec expected = {.tool = tool, .outcome = MAIL_INBOX_AUDIT_INVALID,
        .args_json = args, .want_text = want};
    inbox_setup_audit_args_access_check(test, &expected);
}

static void inbox_setup_audit_args_access_expect_refused(ctest_t *test, uint16_t tool, const char *args,
                                                         const char *want) {
    inbox_setup_audit_args_access_spec expected = {.tool = tool, .outcome = MAIL_INBOX_AUDIT_REFUSED,
        .args_json = args, .want_text = want};
    inbox_setup_audit_args_access_check(test, &expected);
}

static void inbox_setup_audit_args_access_expect_ok(ctest_t *test, uint16_t tool, const char *args,
                                                    const char *want) {
    call_reply fixed;
    mail_setup_viewed viewed;
    CHECK(test, inbox_setup_audit_args_access_call(tool, args));
    CHECK(test, inbox_setup_bench_last_reply(&fixed, inbox_setup_audit_args_access_reply,
                                             sizeof inbox_setup_audit_args_access_reply));
    CHECK_EQ_U64(test, fixed.is_error, 0);
    CHECK_EQ_STR(test, inbox_setup_audit_args_access_reply, want);
    CHECK_EQ_U64(test, inbox_setup_audit_output_total(), 3);
    CHECK_EQ_U64(test, inbox_setup_bench_access_count(), 1);
    CHECK(test, inbox_setup_bench_last_viewed(&viewed));
    CHECK_EQ_U64(test, viewed.outcome, MAIL_INBOX_AUDIT_ALLOWED);
    CHECK_EQ_U64(test, viewed.action, tool - 10);
    CHECK_EQ_U64(test, viewed.items, 1);
}

static void inbox_setup_audit_t_grant_missing_person_refused(ctest_t *test) {
    CHECK(test, inbox_setup_audit_args_access_seed());
    inbox_setup_audit_args_access_expect_invalid(test, 12U, "{}",
        "Refused: invalid grant argument.\n");
}

static void inbox_setup_audit_t_grant_person_wrong_type_refused(ctest_t *test) {
    CHECK(test, inbox_setup_audit_args_access_seed());
    inbox_setup_audit_args_access_expect_invalid(test, 12U, "{\"person\":\"2\"}",
        "Refused: invalid grant argument.\n");
}

static void inbox_setup_audit_t_grant_thread_id_wrong_type_refused(ctest_t *test) {
    CHECK(test, inbox_setup_audit_args_access_seed());
    inbox_setup_audit_args_access_expect_invalid(test, 12U, "{\"person\":2,\"thread_id\":7}",
        "Refused: invalid grant argument.\n");
}

static void inbox_setup_audit_t_grant_end_utc_wrong_type_refused(ctest_t *test) {
    CHECK(test, inbox_setup_audit_args_access_seed());
    inbox_setup_audit_args_access_expect_invalid(test, 12U, "{\"person\":2,\"end_utc\":\"0\"}",
        "Refused: invalid grant argument.\n");
}

static void inbox_setup_audit_t_grant_person_duplicate_refused(ctest_t *test) {
    CHECK(test, inbox_setup_audit_args_access_seed());
    inbox_setup_audit_args_access_expect_invalid(test, 12U, "{\"person\":2,\"person\":2}",
        "Invalid: malformed JSON arguments.\n");
}

static void inbox_setup_audit_t_grant_thread_id_duplicate_refused(ctest_t *test) {
    CHECK(test, inbox_setup_audit_args_access_seed());
    inbox_setup_audit_args_access_expect_invalid(test, 12U,
        "{\"person\":2,\"thread_id\":\"11111111111111111111111111111111\","
        "\"thread_id\":\"22222222222222222222222222222222\"}",
        "Invalid: malformed JSON arguments.\n");
}

static void inbox_setup_audit_t_grant_end_utc_duplicate_refused(ctest_t *test) {
    CHECK(test, inbox_setup_audit_args_access_seed());
    inbox_setup_audit_args_access_expect_invalid(test, 12U, "{\"person\":2,\"end_utc\":0,\"end_utc\":0}",
        "Invalid: malformed JSON arguments.\n");
}

static void inbox_setup_audit_t_grant_person_out_of_range_refused(ctest_t *test) {
    CHECK(test, inbox_setup_audit_args_access_seed());
    inbox_setup_audit_args_access_expect_invalid(test, 12U, "{\"person\":0}",
        "Refused: invalid grant argument.\n");
    inbox_setup_audit_args_access_expect_invalid(test, 12U, "{\"person\":-1}",
        "Refused: invalid grant argument.\n");
    inbox_setup_audit_args_access_expect_invalid(test, 12U, "{\"person\":4294967296}",
        "Refused: invalid grant argument.\n");
}

static void inbox_setup_audit_t_grant_thread_id_invalid_refused(ctest_t *test) {
    CHECK(test, inbox_setup_audit_args_access_seed());
    inbox_setup_audit_args_access_expect_invalid(test, 12U,
        "{\"person\":2,\"thread_id\":\"00000000000000000000000000000000\"}",
        "Refused: invalid grant argument.\n");
    inbox_setup_audit_args_access_expect_invalid(test, 12U,
        "{\"person\":2,\"thread_id\":\"AAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAA\"}",
        "Refused: invalid grant argument.\n");
    inbox_setup_audit_args_access_expect_invalid(test, 12U, "{\"person\":2,\"thread_id\":\"11\"}",
        "Refused: invalid grant argument.\n");
    inbox_setup_audit_args_access_expect_invalid(test, 12U,
        "{\"person\":2,\"thread_id\":\"gggggggggggggggggggggggggggggggg\"}",
        "Refused: invalid grant argument.\n");
}

static void inbox_setup_audit_t_grant_optional_arguments_omitted_accepted(ctest_t *test) {
    const inbox_view_access_book *access;
    uint8_t thread_id[MAIL_ID_BYTES];
    memset(thread_id, 0x11, sizeof thread_id);
    CHECK(test, inbox_setup_audit_args_access_seed());
    inbox_setup_audit_args_access_expect_ok(test, 12U, "{\"person\":2}",
                                            "Granted responder access.\n");
    access = inbox_setup_bench_access();
    CHECK_EQ_U64(test, access->grant_count, 1);
    CHECK(test, inbox_view_has_grant(access, 2, NULL, 1769940000LL));
    inbox_setup_audit_args_access_expect_ok(test, 12U,
        "{\"person\":2,\"thread_id\":\"11111111111111111111111111111111\"}",
        "Granted responder access.\n");
    CHECK_EQ_U64(test, inbox_setup_bench_access()->grant_count, 2);
    CHECK(test, inbox_view_has_grant(inbox_setup_bench_access(), 2, thread_id, 1769940000LL));
    inbox_setup_audit_args_access_expect_ok(test, 12U, "{\"person\":2,\"end_utc\":0}",
                                            "Granted responder access.\n");
    CHECK_EQ_U64(test, inbox_setup_bench_access()->grant_count, 2);
}

static void inbox_setup_audit_t_grant_removed_or_unknown_person_refused(ctest_t *test) {
    CHECK(test, inbox_setup_audit_args_access_seed());
    inbox_setup_audit_args_access_expect_refused(test, 12U, "{\"person\":3}",
        "Refused: person is unknown or removed.\n");
    inbox_setup_audit_args_access_expect_refused(test, 12U, "{\"person\":99}",
        "Refused: person is unknown or removed.\n");
}

static void inbox_setup_audit_t_grant_end_utc_past_refused(ctest_t *test) {
    CHECK(test, inbox_setup_audit_args_access_seed());
    inbox_setup_audit_args_access_expect_refused(test, 12U, "{\"person\":2,\"end_utc\":1769939999}",
        "Refused: end_utc is already in the past.\n");
}

static void inbox_setup_audit_t_grant_end_utc_upper_bound_accepted(ctest_t *test) {
    CHECK(test, inbox_setup_audit_args_access_seed());
    inbox_setup_audit_args_access_expect_ok(test, 12U, "{\"person\":2,\"end_utc\":1801476000}",
                                            "Granted responder access.\n");
    CHECK(test, inbox_view_has_grant(inbox_setup_bench_access(), 2, NULL, 1769940000LL));
    CHECK(test, inbox_view_has_grant(inbox_setup_bench_access(), 2, NULL, 1801476000LL));
    CHECK(test, !inbox_view_has_grant(inbox_setup_bench_access(), 2, NULL, 1801476001LL));
}

static void inbox_setup_audit_t_grant_end_utc_one_past_refused(ctest_t *test) {
    CHECK(test, inbox_setup_audit_args_access_seed());
    inbox_setup_audit_args_access_expect_refused(test, 12U, "{\"person\":2,\"end_utc\":1801476001}",
        "Refused: end_utc exceeds maximum of 31536000 seconds ahead.\n");
}

static void inbox_setup_audit_t_grant_end_utc_zero_accepted(ctest_t *test) {
    CHECK(test, inbox_setup_audit_args_access_seed());
    inbox_setup_audit_args_access_expect_ok(test, 12U, "{\"person\":2,\"end_utc\":0}",
                                            "Granted responder access.\n");
    CHECK(test, inbox_view_has_grant(inbox_setup_bench_access(), 2, NULL, 3600000000LL));
}

static void inbox_setup_audit_t_grant_end_utc_now_accepted(ctest_t *test) {
    CHECK(test, inbox_setup_audit_args_access_seed());
    inbox_setup_audit_args_access_expect_ok(test, 12U, "{\"person\":2,\"end_utc\":1769940000}",
                                            "Granted responder access.\n");
    CHECK(test, inbox_view_has_grant(inbox_setup_bench_access(), 2, NULL, 1769940000LL));
    CHECK(test, !inbox_view_has_grant(inbox_setup_bench_access(), 2, NULL, 1769940001LL));
}

static void inbox_setup_audit_t_grant_already_granted_accepted(ctest_t *test) {
    CHECK(test, inbox_setup_audit_args_access_seed());
    inbox_setup_audit_args_access_expect_ok(test, 12U, "{\"person\":2}",
                                            "Granted responder access.\n");
    inbox_setup_audit_args_access_expect_ok(test, 12U, "{\"person\":2,\"end_utc\":1801476000}",
                                            "Granted responder access.\n");
    CHECK_EQ_U64(test, inbox_setup_bench_access()->grant_count, 1);
    CHECK(test, inbox_view_has_grant(inbox_setup_bench_access(), 2, NULL, 1801476000LL));
}

static void inbox_setup_audit_t_grant_unknown_thread_accepted(ctest_t *test) {
    uint8_t thread_id[MAIL_ID_BYTES];
    uint8_t other_id[MAIL_ID_BYTES];
    memset(thread_id, 0x33, sizeof thread_id);
    memset(other_id, 0x44, sizeof other_id);
    CHECK(test, inbox_setup_audit_args_access_seed());
    inbox_setup_audit_args_access_expect_ok(test, 12U,
        "{\"person\":2,\"thread_id\":\"33333333333333333333333333333333\"}",
        "Granted responder access.\n");
    CHECK_EQ_U64(test, inbox_setup_bench_access()->grant_count, 1);
    CHECK(test, inbox_view_has_grant(inbox_setup_bench_access(), 2, thread_id, 1769940000LL));
    CHECK(test, !inbox_view_has_grant(inbox_setup_bench_access(), 2, other_id, 1769940000LL));
}

static void inbox_setup_audit_t_revoke_missing_person_refused(ctest_t *test) {
    CHECK(test, inbox_setup_audit_args_access_seed());
    inbox_setup_audit_args_access_expect_invalid(test, 13U, "{}",
        "Refused: invalid revoke argument.\n");
}

static void inbox_setup_audit_t_revoke_person_wrong_type_refused(ctest_t *test) {
    CHECK(test, inbox_setup_audit_args_access_seed());
    inbox_setup_audit_args_access_expect_invalid(test, 13U, "{\"person\":\"2\"}",
        "Refused: invalid revoke argument.\n");
}

static void inbox_setup_audit_t_revoke_thread_id_wrong_type_refused(ctest_t *test) {
    CHECK(test, inbox_setup_audit_args_access_seed());
    inbox_setup_audit_args_access_expect_invalid(test, 13U, "{\"person\":2,\"thread_id\":7}",
        "Refused: invalid revoke argument.\n");
}

static void inbox_setup_audit_t_revoke_person_duplicate_refused(ctest_t *test) {
    CHECK(test, inbox_setup_audit_args_access_seed());
    inbox_setup_audit_args_access_expect_invalid(test, 13U, "{\"person\":2,\"person\":2}",
        "Invalid: malformed JSON arguments.\n");
}

static void inbox_setup_audit_t_revoke_thread_id_duplicate_refused(ctest_t *test) {
    CHECK(test, inbox_setup_audit_args_access_seed());
    inbox_setup_audit_args_access_expect_invalid(test, 13U,
        "{\"person\":2,\"thread_id\":\"11111111111111111111111111111111\","
        "\"thread_id\":\"22222222222222222222222222222222\"}",
        "Invalid: malformed JSON arguments.\n");
}

static void inbox_setup_audit_t_revoke_person_out_of_range_refused(ctest_t *test) {
    CHECK(test, inbox_setup_audit_args_access_seed());
    inbox_setup_audit_args_access_expect_invalid(test, 13U, "{\"person\":0}",
        "Refused: invalid revoke argument.\n");
    inbox_setup_audit_args_access_expect_invalid(test, 13U, "{\"person\":-1}",
        "Refused: invalid revoke argument.\n");
    inbox_setup_audit_args_access_expect_invalid(test, 13U, "{\"person\":4294967296}",
        "Refused: invalid revoke argument.\n");
}

static void inbox_setup_audit_t_revoke_thread_id_invalid_refused(ctest_t *test) {
    CHECK(test, inbox_setup_audit_args_access_seed());
    inbox_setup_audit_args_access_expect_invalid(test, 13U,
        "{\"person\":2,\"thread_id\":\"00000000000000000000000000000000\"}",
        "Refused: invalid revoke argument.\n");
    inbox_setup_audit_args_access_expect_invalid(test, 13U,
        "{\"person\":2,\"thread_id\":\"AAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAA\"}",
        "Refused: invalid revoke argument.\n");
    inbox_setup_audit_args_access_expect_invalid(test, 13U, "{\"person\":2,\"thread_id\":\"11\"}",
        "Refused: invalid revoke argument.\n");
    inbox_setup_audit_args_access_expect_invalid(test, 13U,
        "{\"person\":2,\"thread_id\":\"gggggggggggggggggggggggggggggggg\"}",
        "Refused: invalid revoke argument.\n");
}

static void inbox_setup_audit_t_revoke_without_grant_accepted(ctest_t *test) {
    uint64_t before;
    CHECK(test, inbox_setup_audit_args_access_seed());
    before = inbox_setup_audit_state_digest();
    inbox_setup_audit_args_access_expect_ok(test, 13U, "{\"person\":2}",
                                            "Revoked responder access.\n");
    CHECK_EQ_U64(test, inbox_setup_bench_access()->grant_count, 0);
    CHECK_EQ_U64(test, inbox_setup_audit_state_digest(), before);
}

CTEST_SUITE("inbox_setup_audit_args_access",
            {"grant_missing_person_refused", inbox_setup_audit_t_grant_missing_person_refused},
            {"grant_person_wrong_type_refused", inbox_setup_audit_t_grant_person_wrong_type_refused},
            {"grant_thread_id_wrong_type_refused", inbox_setup_audit_t_grant_thread_id_wrong_type_refused},
            {"grant_end_utc_wrong_type_refused", inbox_setup_audit_t_grant_end_utc_wrong_type_refused},
            {"grant_person_duplicate_refused", inbox_setup_audit_t_grant_person_duplicate_refused},
            {"grant_thread_id_duplicate_refused", inbox_setup_audit_t_grant_thread_id_duplicate_refused},
            {"grant_end_utc_duplicate_refused", inbox_setup_audit_t_grant_end_utc_duplicate_refused},
            {"grant_person_out_of_range_refused", inbox_setup_audit_t_grant_person_out_of_range_refused},
            {"grant_thread_id_invalid_refused", inbox_setup_audit_t_grant_thread_id_invalid_refused},
            {"grant_optional_arguments_omitted_accepted", inbox_setup_audit_t_grant_optional_arguments_omitted_accepted},
            {"grant_removed_or_unknown_person_refused", inbox_setup_audit_t_grant_removed_or_unknown_person_refused},
            {"grant_end_utc_past_refused", inbox_setup_audit_t_grant_end_utc_past_refused},
            {"grant_end_utc_upper_bound_accepted", inbox_setup_audit_t_grant_end_utc_upper_bound_accepted},
            {"grant_end_utc_one_past_refused", inbox_setup_audit_t_grant_end_utc_one_past_refused},
            {"grant_end_utc_zero_accepted", inbox_setup_audit_t_grant_end_utc_zero_accepted},
            {"grant_end_utc_now_accepted", inbox_setup_audit_t_grant_end_utc_now_accepted},
            {"grant_already_granted_accepted", inbox_setup_audit_t_grant_already_granted_accepted},
            {"grant_unknown_thread_accepted", inbox_setup_audit_t_grant_unknown_thread_accepted},
            {"revoke_missing_person_refused", inbox_setup_audit_t_revoke_missing_person_refused},
            {"revoke_person_wrong_type_refused", inbox_setup_audit_t_revoke_person_wrong_type_refused},
            {"revoke_thread_id_wrong_type_refused", inbox_setup_audit_t_revoke_thread_id_wrong_type_refused},
            {"revoke_person_duplicate_refused", inbox_setup_audit_t_revoke_person_duplicate_refused},
            {"revoke_thread_id_duplicate_refused", inbox_setup_audit_t_revoke_thread_id_duplicate_refused},
            {"revoke_person_out_of_range_refused", inbox_setup_audit_t_revoke_person_out_of_range_refused},
            {"revoke_thread_id_invalid_refused", inbox_setup_audit_t_revoke_thread_id_invalid_refused},
            {"revoke_without_grant_accepted", inbox_setup_audit_t_revoke_without_grant_accepted})
