#include <stdio.h>

#include "posting_switch_source_print.h"

void posting_switch_source_print_case(const switch_proof_tally *counts, uint32_t case_index) {
    (void)fprintf(stderr, "CASE %u stories=%u refused=%u rows=%u calls=%u waits=%u,%u,%u,%u,%u,%u,%u,%u,%u\n",
                  (unsigned)case_index, (unsigned)counts->stories, (unsigned)counts->refused,
                  (unsigned)counts->rows, (unsigned)counts->calls,
                  (unsigned)counts->waits[0], (unsigned)counts->waits[1],
                  (unsigned)counts->waits[2], (unsigned)counts->waits[3],
                  (unsigned)counts->waits[4], (unsigned)counts->waits[5],
                  (unsigned)counts->waits[6], (unsigned)counts->waits[7],
                  (unsigned)counts->waits[8]);
}

void posting_switch_source_print_refused(const switch_proof_tally *counts) {
    for (uint32_t code = 0u; code < SWITCH_PROOF_LETTERS; code++) {
        if (counts->refused_letter[code] == 0u) continue;
        (void)fprintf(stderr, "CASE REFUSED letter=%c count=%u\n", (char)code,
                      (unsigned)counts->refused_letter[code]);
    }
}
