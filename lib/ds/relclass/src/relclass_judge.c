#include <stdbool.h>
#include <stdint.h>

#include "lib/ds/relclass/relclass.h"
#include "lib/ds/relclass/src/relclass_internal.h"

enum {
    NEEDS_D = RELCLASS_SIGN_IN | RELCLASS_RIGHTS | RELCLASS_PAYMENT | RELCLASS_FOLDERS_NOT_KNOWN | RELCLASS_KIND_UNREAD |
              RELCLASS_KINDS_NOT_KNOWN | RELCLASS_CHECK_NOT_KNOWN | RELCLASS_NO_WAY_BACK,
    NEEDS_C = RELCLASS_OUTSIDE | RELCLASS_FOREIGN | RELCLASS_PROGRAM_NOT_KNOWN | RELCLASS_HANDLERS_NOT_KNOWN |
              RELCLASS_CHECK_SAYS_NO | RELCLASS_ANSWERS_CHANGE,
    BARS_A = RELCLASS_KIND_NEW | RELCLASS_NO_HANDLER | RELCLASS_NEVER_RAN | RELCLASS_CHECK_NOT_PROVEN
};

static relclass_letter letter_of(uint32_t reasons) {
    if ((reasons & NEEDS_D) != 0) return RELCLASS_D;
    if ((reasons & NEEDS_C) != 0) return RELCLASS_C;
    if ((reasons & BARS_A) == 0) return RELCLASS_A;
    return (reasons & RELCLASS_SWITCH_CLOSED) != 0 ? RELCLASS_B : RELCLASS_C;
}

relclass_answer relclass_judge(const relclass_facts *facts) {
    uint32_t reasons = relclass_reasons_of(facts);
    return (relclass_answer){.letter = letter_of(reasons), .reasons = reasons, .decides = false};
}
