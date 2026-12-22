#ifndef SYSTEMS_POSTING_ASSIST_MANUAL_ASK_TESTS_MANUAL_ASK_AUDIT_HELPERS_H
#define SYSTEMS_POSTING_ASSIST_MANUAL_ASK_TESTS_MANUAL_ASK_AUDIT_HELPERS_H

#include <stdint.h>

#include "ctest/ctest.h"
#include "systems/posting/assist/manual_ask/tests/manual_ask_bench.h"

typedef struct manual_ask_audit_expect {
    const char *reply;
    uint32_t outputs;
    uint8_t outcome;
    uint8_t reason;
    uint8_t pad[2];
} manual_ask_audit_expect;

void manual_ask_audit_helpers_check_refusal(ctest_t *test, manual_ask_bench *bench,
                                            const manual_ask_bench_call *call,
                                            const manual_ask_audit_expect *spec);
void manual_ask_audit_helpers_check_allowed(ctest_t *test, manual_ask_bench *bench,
                                            const manual_ask_bench_call *call,
                                            const manual_ask_audit_expect *spec);
void manual_ask_audit_helpers_check_drop(ctest_t *test, manual_ask_bench *bench,
                                         const call_request *req);

#endif
