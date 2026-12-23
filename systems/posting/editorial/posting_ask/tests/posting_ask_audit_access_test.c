#include <stdint.h>

#include "ctest/ctest.h"
#include "posting_ask_audit_kit.h"

static const uint16_t POSTING_ASK_AUDIT_READ_TOOLS[] = {0u, 1u, 8u, 19u, 20u};
static const uint16_t POSTING_ASK_AUDIT_EDIT_TOOLS[] = {2u, 5u, 6u, 7u};
static const uint16_t POSTING_ASK_AUDIT_APPROVE_TOOLS[] = {3u, 4u, 21u, 23u};
static const uint16_t POSTING_ASK_AUDIT_ALL_TOOLS[] = {0u, 1u, 2u, 3u, 4u, 5u, 6u, 7u, 8u, 19u, 20u, 21u, 23u};

typedef struct posting_ask_audit_access_case {
    const uint16_t *tools;
    uint32_t count;
    uint8_t caller;
    uint8_t reason;
} posting_ask_audit_access_case;

static void posting_ask_audit_access_expect_all(ctest_t *test, const posting_ask_audit_access_case *spec) {
    posting_ask_audit_call call = {.tool = 0u, .caller = spec->caller, .person = 5u, .args = "{}"};
    for (uint32_t idx = 0u; idx < spec->count; idx++) {
        call.tool = spec->tools[idx];
        posting_ask_audit_refused(test, &call, POSTING_OUTCOME_REFUSED, spec->reason);
    }
}

static void t_posting_ask_audit_service_reader_refused_every_tool(ctest_t *test) {
    posting_ask_audit_access_case spec = {POSTING_ASK_AUDIT_ALL_TOOLS,
                                          sizeof POSTING_ASK_AUDIT_ALL_TOOLS / sizeof POSTING_ASK_AUDIT_ALL_TOOLS[0],
                                          CALL_CALLER_READER, POSTING_REASON_CALLER_CLASS};
    posting_ask_audit_open(test);
    posting_ask_audit_grant_editor(test, 5u, 2u);
    posting_ask_audit_grant_approver(test, 5u, 1u);
    posting_ask_audit_snapshot();
    posting_ask_audit_access_expect_all(test, &spec);
}

static void t_posting_ask_audit_log_mode_refused_every_tool(ctest_t *test) {
    posting_ask_audit_access_case spec = {POSTING_ASK_AUDIT_ALL_TOOLS,
                                          sizeof POSTING_ASK_AUDIT_ALL_TOOLS / sizeof POSTING_ASK_AUDIT_ALL_TOOLS[0],
                                          CALL_CALLER_LOGGED, POSTING_REASON_CALLER_CLASS};
    posting_ask_audit_open(test);
    posting_ask_audit_grant_editor(test, 5u, 2u);
    posting_ask_audit_grant_approver(test, 5u, 1u);
    posting_ask_audit_snapshot();
    posting_ask_audit_access_expect_all(test, &spec);
}

static void t_posting_ask_audit_person_zero_refused_every_tool(ctest_t *test) {
    posting_ask_audit_call call = {.tool = 0u, .caller = CALL_CALLER_PERSON, .person = 0u, .args = "{}"};
    posting_ask_audit_open(test);
    posting_ask_audit_grant_editor(test, 5u, 2u);
    posting_ask_audit_grant_approver(test, 5u, 1u);
    posting_ask_audit_snapshot();
    for (uint32_t idx = 0u; idx < sizeof POSTING_ASK_AUDIT_ALL_TOOLS / sizeof POSTING_ASK_AUDIT_ALL_TOOLS[0]; idx++) {
        call.tool = POSTING_ASK_AUDIT_ALL_TOOLS[idx];
        posting_ask_audit_refused(test, &call, POSTING_OUTCOME_REFUSED, POSTING_REASON_CALLER_CLASS);
    }
}

static void t_posting_ask_audit_no_role_refused_every_tool(ctest_t *test) {
    posting_ask_audit_call call = {.tool = 0u, .caller = CALL_CALLER_PERSON, .person = 17u, .args = "{}"};
    posting_ask_audit_open(test);
    posting_ask_audit_snapshot();
    for (uint32_t idx = 0u; idx < sizeof POSTING_ASK_AUDIT_READ_TOOLS / sizeof POSTING_ASK_AUDIT_READ_TOOLS[0]; idx++) {
        call.tool = POSTING_ASK_AUDIT_READ_TOOLS[idx];
        posting_ask_audit_refused(test, &call, POSTING_OUTCOME_REFUSED, POSTING_REASON_ROLE_DENIED);
    }
    for (uint32_t idx = 0u; idx < sizeof POSTING_ASK_AUDIT_EDIT_TOOLS / sizeof POSTING_ASK_AUDIT_EDIT_TOOLS[0]; idx++) {
        call.tool = POSTING_ASK_AUDIT_EDIT_TOOLS[idx];
        posting_ask_audit_refused(test, &call, POSTING_OUTCOME_REFUSED, POSTING_REASON_ROLE_DENIED);
    }
    for (uint32_t idx = 0u; idx < sizeof POSTING_ASK_AUDIT_APPROVE_TOOLS / sizeof POSTING_ASK_AUDIT_APPROVE_TOOLS[0]; idx++) {
        call.tool = POSTING_ASK_AUDIT_APPROVE_TOOLS[idx];
        posting_ask_audit_refused(test, &call, POSTING_OUTCOME_REFUSED, POSTING_REASON_NOT_APPROVER);
    }
}

static void t_posting_ask_audit_reader_refused_editor_tools(ctest_t *test) {
    posting_ask_audit_access_case spec = {POSTING_ASK_AUDIT_EDIT_TOOLS,
                                          sizeof POSTING_ASK_AUDIT_EDIT_TOOLS / sizeof POSTING_ASK_AUDIT_EDIT_TOOLS[0],
                                          CALL_CALLER_PERSON, POSTING_REASON_ROLE_DENIED};
    posting_ask_audit_open(test);
    posting_ask_audit_grant_editor(test, 11u, 1u);
    posting_ask_audit_snapshot();
    posting_ask_audit_access_expect_all(test, &spec);
}

static void t_posting_ask_audit_editor_without_approver_refused(ctest_t *test) {
    posting_ask_audit_call call = {.tool = 0u, .caller = CALL_CALLER_PERSON, .person = 12u, .args = "{}"};
    posting_ask_audit_open(test);
    posting_ask_audit_grant_editor(test, 12u, 2u);
    posting_ask_audit_snapshot();
    for (uint32_t idx = 0u; idx < sizeof POSTING_ASK_AUDIT_APPROVE_TOOLS / sizeof POSTING_ASK_AUDIT_APPROVE_TOOLS[0]; idx++) {
        call.tool = POSTING_ASK_AUDIT_APPROVE_TOOLS[idx];
        posting_ask_audit_refused(test, &call, POSTING_OUTCOME_REFUSED, POSTING_REASON_NOT_APPROVER);
    }
}

static void t_posting_ask_audit_unknown_tool_refused_once(ctest_t *test) {
    static const uint16_t unknown_tools[] = {24u, 25u, 159u};
    posting_ask_audit_call call = {.tool = 0u, .caller = CALL_CALLER_PERSON, .person = 5u, .args = "{}"};
    posting_ask_audit_open(test);
    posting_ask_audit_grant_editor(test, 5u, 2u);
    posting_ask_audit_grant_approver(test, 5u, 1u);
    posting_ask_audit_snapshot();
    for (uint32_t idx = 0u; idx < sizeof unknown_tools / sizeof unknown_tools[0]; idx++) {
        call.tool = unknown_tools[idx];
        posting_ask_audit_refused(test, &call, POSTING_OUTCOME_REFUSED, POSTING_REASON_UNKNOWN_TOOL);
    }
}

CTEST_SUITE("posting_ask_audit_access",
            {"service_reader_refused_every_tool", t_posting_ask_audit_service_reader_refused_every_tool},
            {"log_mode_refused_every_tool", t_posting_ask_audit_log_mode_refused_every_tool},
            {"person_zero_refused_every_tool", t_posting_ask_audit_person_zero_refused_every_tool},
            {"no_role_refused_every_tool", t_posting_ask_audit_no_role_refused_every_tool},
            {"reader_refused_editor_tools", t_posting_ask_audit_reader_refused_editor_tools},
            {"editor_without_approver_refused", t_posting_ask_audit_editor_without_approver_refused},
            {"unknown_tool_refused_once", t_posting_ask_audit_unknown_tool_refused_once})
