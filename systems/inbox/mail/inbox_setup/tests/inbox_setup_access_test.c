#include <stdint.h>
#include <stdio.h>
#include <string.h>

#include "ctest/ctest.h"
#include "systems/inbox/mail/inbox_setup/tests/inbox_setup_bench.h"

static inbox_setup_bench setup_acc_bench;
static char setup_acc_reply[512];
static char setup_acc_args[256];

static bool inbox_setup_acc_call(uint8_t caller, uint32_t person, uint16_t tool, const char *args) {
    inbox_setup_call_spec spec = {.caller = caller, .person = person, .tool = tool, .args_json = args};
    return inbox_setup_bench_call(&setup_acc_bench, &spec);
}

static bool inbox_setup_acc_seed(void) {
    if (!inbox_setup_bench_open(&setup_acc_bench)) return false;
    if (!inbox_setup_bench_seed_owner(&setup_acc_bench, "owner-fake@example.invalid")) return false;
    if (!inbox_setup_bench_add_person(&setup_acc_bench, 1, "Owner One", "owner-fake@example.invalid")) return false;
    if (!inbox_setup_bench_add_person(&setup_acc_bench, 2, "Staff Two", "staff-fake@example.invalid")) return false;
    if (!inbox_setup_bench_add_person(&setup_acc_bench, 3, "Gone Three", "gone-fake@example.invalid")) return false;
    return inbox_setup_bench_remove_person(&setup_acc_bench, 3);
}

static void inbox_setup_acc_expect_err(ctest_t *test, uint16_t tool, const char *args, const char *want) {
    call_reply fixed;
    CHECK(test, inbox_setup_acc_call(1, 1, tool, args));
    CHECK(test, inbox_setup_bench_last_reply(&fixed, setup_acc_reply, sizeof setup_acc_reply));
    CHECK_EQ_U64(test, fixed.is_error, 1);
    CHECK_EQ_STR(test, setup_acc_reply, want);
}

static void t_non_owners_refused_on_every_tool(ctest_t *test) {
    call_reply fixed;
    mail_setup_viewed viewed;
    CHECK(test, inbox_setup_acc_seed());
    for (uint16_t tool = 11; tool <= 16; tool++) {
        CHECK(test, inbox_setup_acc_call(1, 2, tool, "{}"));
        CHECK(test, inbox_setup_bench_last_reply(&fixed, setup_acc_reply, sizeof setup_acc_reply));
        CHECK_EQ_U64(test, fixed.is_error, 1);
        CHECK_EQ_STR(test, setup_acc_reply, "Refused: owner access is required.\n");
        CHECK_EQ_U64(test, inbox_setup_bench_viewed_count(), 1);
        CHECK(test, inbox_setup_bench_last_viewed(&viewed));
        CHECK_EQ_U64(test, viewed.outcome, 2);
        CHECK_EQ_U64(test, viewed.action, (uint64_t)(tool - 10));
        CHECK(test, inbox_setup_acc_call(2, 1, tool, "{}"));
        CHECK(test, inbox_setup_bench_last_reply(&fixed, setup_acc_reply, sizeof setup_acc_reply));
        CHECK_EQ_STR(test, setup_acc_reply, "Refused: caller not permitted.\n");
        CHECK(test, inbox_setup_acc_call(1, 3, tool, "{}"));
        CHECK(test, inbox_setup_bench_last_reply(&fixed, setup_acc_reply, sizeof setup_acc_reply));
        CHECK_EQ_STR(test, setup_acc_reply, "Refused: caller not permitted.\n");
    }
    CHECK_EQ_U64(test, inbox_setup_audit_held(inbox_setup_bench_audit(), true), 18);
    CHECK_EQ_U64(test, inbox_setup_audit_held(inbox_setup_bench_audit(), false), 0);
}

static void t_grant_refuses_unknown_or_removed_person(ctest_t *test) {
    CHECK(test, inbox_setup_acc_seed());
    inbox_setup_acc_expect_err(test, 12, "{\"person\":3}", "Refused: person is unknown or removed.\n");
    CHECK_EQ_U64(test, inbox_setup_bench_access_count(), 0);
    inbox_setup_acc_expect_err(test, 12, "{\"person\":99}", "Refused: person is unknown or removed.\n");
    CHECK_EQ_U64(test, inbox_setup_bench_access_count(), 0);
}

static void t_grant_end_utc_bounds_and_revoke(ctest_t *test) {
    call_reply fixed;
    int64_t now_s = 1769940000;
    CHECK(test, inbox_setup_acc_seed());
    snprintf(setup_acc_args, sizeof setup_acc_args, "{\"person\":2,\"end_utc\":%lld}", (long long)(now_s - 10));
    inbox_setup_acc_expect_err(test, 12, setup_acc_args, "Refused: end_utc is already in the past.\n");
    snprintf(setup_acc_args, sizeof setup_acc_args, "{\"person\":2,\"end_utc\":%lld}", (long long)(now_s + 31536001));
    inbox_setup_acc_expect_err(test, 12, setup_acc_args,
                               "Refused: end_utc exceeds maximum of 31536000 seconds ahead.\n");
    snprintf(setup_acc_args, sizeof setup_acc_args, "{\"person\":2,\"end_utc\":%lld}", (long long)(now_s + 3600));
    CHECK(test, inbox_setup_acc_call(1, 1, 12, setup_acc_args));
    CHECK(test, inbox_setup_bench_last_reply(&fixed, setup_acc_reply, sizeof setup_acc_reply));
    CHECK_EQ_U64(test, fixed.is_error, 0);
    CHECK(test, inbox_view_has_grant(inbox_setup_bench_access(), 2, NULL, now_s + 3600));
    CHECK(test, !inbox_view_has_grant(inbox_setup_bench_access(), 2, NULL, now_s + 3601));
    CHECK(test, inbox_setup_acc_call(1, 1, 13, "{\"person\":2}"));
    CHECK(test, !inbox_view_has_grant(inbox_setup_bench_access(), 2, NULL, now_s));
}

static void t_refused_audit_folds_after_64_rows(ctest_t *test) {
    const inbox_setup_audit_row *newest;
    CHECK(test, inbox_setup_acc_seed());
    for (uint32_t step = 0; step < 70; step++) {
        CHECK(test, inbox_setup_acc_call(1, 2, 11, "{}"));
    }
    CHECK_EQ_U64(test, inbox_setup_audit_held(inbox_setup_bench_audit(), true), 65);
    newest = inbox_setup_audit_newest(inbox_setup_bench_audit(), true, 0);
    CHECK(test, newest != NULL);
    CHECK_EQ_U64(test, newest->rest, 1);
    CHECK_EQ_U64(test, newest->calls, 6);
}

static void t_tools_outside_range_ignored(ctest_t *test) {
    CHECK(test, inbox_setup_acc_seed());
    CHECK(test, inbox_setup_acc_call(1, 1, 0, "{}"));
    CHECK_EQ_U64(test, inbox_setup_bench_viewed_count(), 0);
    CHECK(test, inbox_setup_acc_call(1, 1, 10, "{}"));
    CHECK_EQ_U64(test, inbox_setup_bench_viewed_count(), 0);
    CHECK(test, inbox_setup_acc_call(1, 1, 17, "{}"));
    CHECK_EQ_U64(test, inbox_setup_bench_viewed_count(), 0);
}

CTEST_SUITE("inbox_setup_access",
            {"non_owners_refused_on_every_tool", t_non_owners_refused_on_every_tool},
            {"grant_refuses_unknown_or_removed_person", t_grant_refuses_unknown_or_removed_person},
            {"grant_end_utc_bounds_and_revoke", t_grant_end_utc_bounds_and_revoke},
            {"refused_audit_folds_after_64_rows", t_refused_audit_folds_after_64_rows},
            {"tools_outside_range_ignored", t_tools_outside_range_ignored})
