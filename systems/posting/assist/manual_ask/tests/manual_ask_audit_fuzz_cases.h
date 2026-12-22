#ifndef SYSTEMS_POSTING_ASSIST_MANUAL_ASK_TESTS_MANUAL_ASK_AUDIT_FUZZ_CASES_H
#define SYSTEMS_POSTING_ASSIST_MANUAL_ASK_TESTS_MANUAL_ASK_AUDIT_FUZZ_CASES_H

#include <stdint.h>

#include "systems/posting/assist/manual_ask/tests/manual_ask_bench.h"

void manual_ask_audit_fuzz_cases_run_direct(const uint8_t *data);
void manual_ask_audit_fuzz_cases_run_fold(manual_ask_bench *bench, const uint8_t *data);

#endif
