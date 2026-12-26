#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#include "lib/ds/pickrule/pickrule.h"
#include "lib/ds/pickrule/src/pickrule_internal.h"

static pickrule_right right_by_loan(const pickrule_case *asked, const pickrule_loan *loan) {
    if (loan->person != 0 && loan->person != asked->question->person) return PICKRULE_RIGHT_NONE;
    if (loan->goal != 0 && loan->goal != asked->question->goal) return PICKRULE_RIGHT_OTHER_GOAL;
    return asked->now_us < loan->until_us ? PICKRULE_RIGHT_LENT : PICKRULE_RIGHT_LOAN_OVER;
}

static pickrule_right right_of(const pickrule_case *asked, const pickrule_account *account) {
    pickrule_right best = PICKRULE_RIGHT_NONE;
    if (asked->question->own_work) return account->for_own_work ? PICKRULE_RIGHT_OWN : PICKRULE_RIGHT_NONE;
    if (account->owner == asked->question->person) return PICKRULE_RIGHT_OWN;
    for (uint32_t index = 0; index < asked->rows->loan_count; index++) {
        const pickrule_loan *loan = &asked->rows->loans[index];
        pickrule_right right = loan->account == account->number ? right_by_loan(asked, loan) : PICKRULE_RIGHT_NONE;
        if (right < best) best = right;
    }
    return best;
}

static bool goes_before(pickrule_candidate left, pickrule_candidate right) {
    if (left.right != right.right) return left.right < right.right;
    return left.account->number < right.account->number;
}

pickrule_candidate pickrule_named(const pickrule_case *asked, uint32_t vendor, uint64_t number) {
    for (uint32_t index = 0; index < asked->rows->account_count; index++) {
        const pickrule_account *account = &asked->rows->accounts[index];
        if (number != 0 && account->number == number && account->vendor == vendor) {
            return (pickrule_candidate){account, right_of(asked, account)};
        }
    }
    return (pickrule_candidate){NULL, PICKRULE_RIGHT_NONE};
}

pickrule_candidate pickrule_next(const pickrule_case *asked, uint32_t vendor, pickrule_candidate after) {
    pickrule_candidate best = {NULL, PICKRULE_RIGHT_NONE};
    for (uint32_t index = 0; index < asked->rows->account_count; index++) {
        pickrule_candidate found = {&asked->rows->accounts[index], PICKRULE_RIGHT_NONE};
        if (found.account->number == 0 || found.account->vendor != vendor) continue;
        found.right = right_of(asked, found.account);
        if (found.right == PICKRULE_RIGHT_NONE) continue;
        if (after.account != NULL && !goes_before(after, found)) continue;
        if (best.account == NULL || goes_before(found, best)) best = found;
    }
    return best;
}
