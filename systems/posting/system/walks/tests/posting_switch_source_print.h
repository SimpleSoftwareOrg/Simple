#ifndef SYSTEMS_POSTING_SYSTEM_WALKS_TESTS_POSTING_SWITCH_SOURCE_PRINT_H
#define SYSTEMS_POSTING_SYSTEM_WALKS_TESTS_POSTING_SWITCH_SOURCE_PRINT_H

#include <stdint.h>

enum { SWITCH_PROOF_WAITS = 9, SWITCH_PROOF_LETTERS = 256 };

typedef struct switch_proof_tally {
    uint32_t stories;
    uint32_t refused;
    uint32_t rows;
    uint32_t calls;
    uint32_t missing;
    uint32_t wrong;
    uint32_t rows_over;
    uint32_t calls_over;
    uint32_t waits[SWITCH_PROOF_WAITS];
    uint32_t refused_letter[SWITCH_PROOF_LETTERS];
} switch_proof_tally;

void posting_switch_source_print_case(const switch_proof_tally *counts, uint32_t case_index);
void posting_switch_source_print_refused(const switch_proof_tally *counts);

#endif
