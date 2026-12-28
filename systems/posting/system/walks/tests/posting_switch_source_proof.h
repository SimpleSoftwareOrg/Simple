#ifndef SYSTEMS_POSTING_SYSTEM_WALKS_TESTS_POSTING_SWITCH_SOURCE_PROOF_H
#define SYSTEMS_POSTING_SYSTEM_WALKS_TESTS_POSTING_SWITCH_SOURCE_PROOF_H

#include <stdbool.h>
#include <stdint.h>

#include "ctest/ctest.h"

enum { SWITCH_PROOF_CASES = 21 };

void posting_switch_source_proof_case(ctest_t *test, uint32_t case_index);
uint32_t posting_switch_source_proof_row_page(uint32_t count);
uint32_t posting_switch_source_proof_call_page(uint32_t count);
bool posting_switch_source_proof_call_matches_case(uint8_t item_kind, uint32_t item_revision,
                                                  uint8_t call_kind, uint32_t call_revision);

#endif
