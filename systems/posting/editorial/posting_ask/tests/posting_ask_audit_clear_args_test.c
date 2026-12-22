#include <stdint.h>
#include <stdio.h>

#include "ctest/ctest.h"
#include "posting_ask_audit_kit.h"

static const char *const POSTING_ASK_AUDIT_CLEAR_SITE_NAMES[] = {"site_id", "site"};
static const char *const POSTING_ASK_AUDIT_CLEAR_REASON_NAMES[] = {"reason", "stop_reason"};
static const char *const POSTING_ASK_AUDIT_CLEAR_BAD_TYPES[] = {"\"1\"", "true", "null", "[]", "{}"};

static void posting_ask_audit_clear_setup(ctest_t *test) {
    posting_ask_audit_open(test);
    posting_ask_audit_grant_editor(test, 5u, 2u);
    posting_ask_audit_grant_approver(test, 5u, 1u);
    posting_ask_audit_snapshot();
}

static void posting_ask_audit_clear_refused_table(ctest_t *test, const char *const *cases, uint32_t count) {
    posting_ask_audit_call call = {.tool = POSTING_TOOL_CLEAR, .caller = CALL_CALLER_PERSON, .person = 5u, .args = "{}"};
    for (uint32_t idx = 0u; idx < count; idx++) {
        call.args = cases[idx];
        posting_ask_audit_refused(test, &call, POSTING_OUTCOME_INVALID, POSTING_REASON_BAD_ARGS);
    }
}

static void t_posting_ask_audit_clear_missing_fields_refused(ctest_t *test) {
    static const char *const cases[] = {"{}", "{\"site_id\":1}", "{\"site\":1}",
                                        "{\"reason\":1}", "{\"stop_reason\":1}"};
    posting_ask_audit_clear_setup(test);
    posting_ask_audit_clear_refused_table(test, cases, sizeof cases / sizeof cases[0]);
}

static void t_posting_ask_audit_clear_wrong_type_refused(ctest_t *test) {
    char args[256];
    posting_ask_audit_call call = {.tool = POSTING_TOOL_CLEAR, .caller = CALL_CALLER_PERSON, .person = 5u, .args = args};
    posting_ask_audit_clear_setup(test);
    for (uint32_t name_idx = 0u; name_idx < 2u; name_idx++) {
        for (uint32_t value_idx = 0u; value_idx < 5u; value_idx++) {
            (void)snprintf(args, sizeof args, "{\"%s\":%s,\"reason\":1}",
                           POSTING_ASK_AUDIT_CLEAR_SITE_NAMES[name_idx],
                           POSTING_ASK_AUDIT_CLEAR_BAD_TYPES[value_idx]);
            posting_ask_audit_refused(test, &call, POSTING_OUTCOME_INVALID, POSTING_REASON_BAD_ARGS);
        }
    }
    for (uint32_t name_idx = 0u; name_idx < 2u; name_idx++) {
        for (uint32_t value_idx = 0u; value_idx < 5u; value_idx++) {
            (void)snprintf(args, sizeof args, "{\"site_id\":1,\"%s\":%s}",
                           POSTING_ASK_AUDIT_CLEAR_REASON_NAMES[name_idx],
                           POSTING_ASK_AUDIT_CLEAR_BAD_TYPES[value_idx]);
            posting_ask_audit_refused(test, &call, POSTING_OUTCOME_INVALID, POSTING_REASON_BAD_ARGS);
        }
    }
}

static void t_posting_ask_audit_clear_site_bounds_refused(ctest_t *test) {
    static const char *const cases[] = {
        "{\"site_id\":0,\"reason\":1}", "{\"site_id\":65536,\"reason\":1}", "{\"site_id\":-1,\"reason\":1}",
        "{\"site\":0,\"reason\":1}", "{\"site\":65536,\"reason\":1}", "{\"site\":-1,\"reason\":1}"
    };
    posting_ask_audit_clear_setup(test);
    posting_ask_audit_clear_refused_table(test, cases, sizeof cases / sizeof cases[0]);
}

static void t_posting_ask_audit_clear_reason_bounds_refused(ctest_t *test) {
    static const char *const cases[] = {
        "{\"site_id\":1,\"reason\":0}", "{\"site_id\":1,\"reason\":12}", "{\"site_id\":1,\"reason\":-1}",
        "{\"site_id\":1,\"stop_reason\":0}", "{\"site_id\":1,\"stop_reason\":12}", "{\"site_id\":1,\"stop_reason\":-1}"
    };
    posting_ask_audit_clear_setup(test);
    posting_ask_audit_clear_refused_table(test, cases, sizeof cases / sizeof cases[0]);
}

static void t_posting_ask_audit_clear_aliases_both_refused(ctest_t *test) {
    static const char *const cases[] = {
        "{\"site_id\":1,\"site\":1,\"reason\":1}", "{\"site_id\":1,\"reason\":1,\"stop_reason\":1}",
        "{\"site_id\":1,\"site\":1}", "{\"site_id\":1,\"site_id\":2,\"reason\":1}",
        "{\"site\":1,\"site\":2,\"reason\":1}",
        "{\"site_id\":1,\"reason\":1,\"reason\":2}", "{\"site_id\":1,\"stop_reason\":1,\"stop_reason\":2}",
        "{\"site_id\":1,\"reason\":1,\"extra\":1}"
    };
    posting_ask_audit_clear_setup(test);
    posting_ask_audit_clear_refused_table(test, cases, sizeof cases / sizeof cases[0]);
}

static void t_posting_ask_audit_clear_bounds_accepted(ctest_t *test) {
    static const char *const cases[] = {
        "{\"site_id\":1,\"reason\":1}", "{\"site_id\":65535,\"reason\":1}",
        "{\"site_id\":1,\"reason\":11}", "{\"site\":23,\"reason\":4}",
        "{\"site_id\":23,\"stop_reason\":4}", "{\"site\":65535,\"stop_reason\":11}"
    };
    posting_ask_audit_call call = {.tool = POSTING_TOOL_CLEAR, .caller = CALL_CALLER_PERSON, .person = 5u, .args = "{}"};
    posting_ask_audit_clear_setup(test);
    for (uint32_t idx = 0u; idx < sizeof cases / sizeof cases[0]; idx++) {
        call.args = cases[idx];
        posting_ask_audit_ok(test, &call);
        CHECK_EQ_U64(test, posting_ask_bench_count(posting_ask_audit_bench_ref(), EDITORIAL_DESK_CLEARED), 1u);
    }
}

CTEST_SUITE("posting_ask_audit_clear_args",
            {"clear_missing_fields_refused", t_posting_ask_audit_clear_missing_fields_refused},
            {"clear_wrong_type_refused", t_posting_ask_audit_clear_wrong_type_refused},
            {"clear_site_bounds_refused", t_posting_ask_audit_clear_site_bounds_refused},
            {"clear_reason_bounds_refused", t_posting_ask_audit_clear_reason_bounds_refused},
            {"clear_aliases_both_refused", t_posting_ask_audit_clear_aliases_both_refused},
            {"clear_bounds_accepted", t_posting_ask_audit_clear_bounds_accepted})
