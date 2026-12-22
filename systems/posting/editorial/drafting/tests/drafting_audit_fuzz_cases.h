#ifndef SYSTEMS_POSTING_EDITORIAL_DRAFTING_TESTS_DRAFTING_AUDIT_FUZZ_CASES_H
#define SYSTEMS_POSTING_EDITORIAL_DRAFTING_TESTS_DRAFTING_AUDIT_FUZZ_CASES_H

#include <stdint.h>

#include "lib/rt/evtest/evtest.h"
#include "systems/posting/editorial/drafting/drafting.h"

void drafting_audit_fuzz_fold_case(const uint8_t *record, drafting_state *state, evtest *bench);
void drafting_audit_fuzz_capacity_case(const uint8_t *record, drafting_state *state, evtest *bench);
void drafting_audit_fuzz_step_case(const uint8_t *record, evtest *bench);

#endif
