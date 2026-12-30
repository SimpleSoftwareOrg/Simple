#ifndef LIB_DS_PICKRULE_SRC_PICKRULE_INTERNAL_H
#define LIB_DS_PICKRULE_SRC_PICKRULE_INTERNAL_H

#include <stdint.h>

#include "lib/ds/pickrule/pickrule.h"

typedef enum {
    PICKRULE_RIGHT_OWN = 0,
    PICKRULE_RIGHT_LENT,
    PICKRULE_RIGHT_LOAN_OVER,
    PICKRULE_RIGHT_OTHER_GOAL,
    PICKRULE_RIGHT_NONE
} pickrule_right;

typedef struct pickrule_case {
    const pickrule_rows *rows;
    const pickrule_question *question;
    int64_t now_us;
} pickrule_case;

typedef struct pickrule_candidate {
    const pickrule_account *account;
    pickrule_right right;
} pickrule_candidate;

__attribute__((warn_unused_result)) pickrule_candidate pickrule_named(const pickrule_case *asked, uint32_t vendor, uint64_t number);
__attribute__((warn_unused_result)) pickrule_candidate pickrule_next(const pickrule_case *asked, uint32_t vendor, pickrule_candidate after);
__attribute__((warn_unused_result)) pickrule_reason pickrule_verdict(const pickrule_case *asked, const pickrule_rung *rung, pickrule_candidate candidate);
__attribute__((warn_unused_result)) pickrule_vendor pickrule_vendor_of(const pickrule_rows *rows, uint32_t vendor);

#endif
