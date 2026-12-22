#include <string.h>

#include "manual_ask_audit_helpers.h"

static uint64_t manual_ask_audit_helpers_conn(const manual_ask_bench_call *call) {
    return call->conn == 0u ? 1u : call->conn;
}

static void manual_ask_audit_helpers_check_audit(ctest_t *test, const manual_ask_bench *bench,
                                                 const manual_ask_bench_call *call,
                                                 const manual_ask_audit_expect *spec) {
    assist_manual_audited audit = {0};
    CHECK(test, manual_ask_bench_audit(bench, &audit));
    CHECK_EQ_U64(test, audit.outcome, spec->outcome);
    CHECK_EQ_U64(test, audit.reason, spec->reason);
    CHECK_EQ_U64(test, audit.action, (uint64_t)(call->tool - MANUAL_ASK_TOOL_BASE));
    CHECK_EQ_U64(test, audit.caller, call->caller);
    CHECK_EQ_U64(test, audit.person, call->person);
    CHECK_EQ_U64(test, audit.call_conn, manual_ask_audit_helpers_conn(call));
}

void manual_ask_audit_helpers_check_refusal(ctest_t *test, manual_ask_bench *bench,
                                            const manual_ask_bench_call *call,
                                            const manual_ask_audit_expect *spec) {
    manual_ask_audit_mark_state();
    CHECK_EQ_I64(test, manual_ask_bench_ask(bench, call), EVTEST_OK);
    CHECK_EQ_U64(test, bench->reply_error, 1u);
    CHECK_EQ_STR(test, bench->reply_text, spec->reply);
    CHECK_EQ_U64(test, manual_ask_audit_output_total(bench), 2u);
    CHECK_EQ_U64(test, manual_ask_bench_count(bench, ASSIST_MANUAL_AUDITED), 1u);
    CHECK_EQ_U64(test, manual_ask_bench_count(bench, ASSIST_CALL_REPLY), 1u);
    CHECK(test, manual_ask_bench_records_valid(bench));
    manual_ask_audit_helpers_check_audit(test, bench, call, spec);
    CHECK(test, manual_ask_audit_state_same());
}

void manual_ask_audit_helpers_check_allowed(ctest_t *test, manual_ask_bench *bench,
                                            const manual_ask_bench_call *call,
                                            const manual_ask_audit_expect *spec) {
    manual_ask_audit_mark_state();
    CHECK_EQ_I64(test, manual_ask_bench_ask(bench, call), EVTEST_OK);
    CHECK_EQ_U64(test, bench->reply_error, 0u);
    CHECK_EQ_U64(test, manual_ask_audit_output_total(bench), spec->outputs);
    CHECK_EQ_U64(test, manual_ask_bench_count(bench, ASSIST_MANUAL_AUDITED), 1u);
    CHECK_EQ_U64(test, manual_ask_bench_count(bench, ASSIST_CALL_REPLY), 1u);
    CHECK(test, manual_ask_bench_records_valid(bench));
    manual_ask_audit_helpers_check_audit(test, bench, call, spec);
    CHECK(test, manual_ask_audit_state_same());
}

void manual_ask_audit_helpers_check_drop(ctest_t *test, manual_ask_bench *bench,
                                         const call_request *req) {
    static const unsigned char tail[] = "{ }";
    manual_ask_audit_mark_state();
    CHECK_EQ_I64(test, manual_ask_audit_ask_stored(bench, req, tail, 2u), EVTEST_OK);
    CHECK_EQ_U64(test, manual_ask_audit_output_total(bench), 0u);
    CHECK_EQ_U64(test, manual_ask_bench_count(bench, ASSIST_MANUAL_AUDITED), 0u);
    CHECK(test, manual_ask_audit_state_same());
}
