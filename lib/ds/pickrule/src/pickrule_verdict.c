#include <stdbool.h>
#include <stdint.h>

#include "lib/ds/pickrule/pickrule.h"
#include "lib/ds/pickrule/src/pickrule_internal.h"

pickrule_vendor pickrule_vendor_of(const pickrule_rows *rows, uint32_t vendor) {
    for (uint32_t index = 0; index < rows->vendor_count; index++) {
        if (rows->vendors[index].number == vendor) return rows->vendors[index];
    }
    return (pickrule_vendor){.number = vendor};
}

static pickrule_reason verdict_of_right(const pickrule_question *question, pickrule_right right) {
    switch (right) {
        case PICKRULE_RIGHT_OWN:
        case PICKRULE_RIGHT_LENT: return PICKRULE_NO_REASON;
        case PICKRULE_RIGHT_LOAN_OVER: return PICKRULE_LOAN_OVER;
        case PICKRULE_RIGHT_OTHER_GOAL: return PICKRULE_LOAN_OTHER_GOAL;
        case PICKRULE_RIGHT_NONE: break;
    }
    return question->own_work ? PICKRULE_NOT_FOR_OWN_WORK : PICKRULE_NOT_YOURS;
}

static pickrule_reason verdict_of_login(const pickrule_question *question, const pickrule_vendor *vendor,
                                        const pickrule_rung *rung, const pickrule_account *account) {
    bool plan = account->login == PICKRULE_LOGIN_PLAN;
    bool known = plan || account->login == PICKRULE_LOGIN_KEY;
    bool own_program = vendor->own_program != 0 && vendor->own_program == rung->program;
    if (!known || (question->logins & (uint32_t)account->login) == 0) return PICKRULE_LOGIN_KIND;
    if (!account->of_factory_owner && vendor->login_of_others != PICKRULE_YES) return PICKRULE_LOGIN_OF_OTHERS;
    return plan && !own_program ? PICKRULE_PROGRAM_OF_OTHERS : PICKRULE_NO_REASON;
}

static pickrule_reason verdict_of_code(pickrule_code code, const pickrule_vendor *vendor, const pickrule_rung *rung) {
    if (code != PICKRULE_CODE_PRIVATE && vendor->public_code != PICKRULE_YES) return PICKRULE_PUBLIC_CODE;
    return code != PICKRULE_CODE_PUBLIC && rung->keeps != PICKRULE_NO ? PICKRULE_PRIVATE_CODE : PICKRULE_NO_REASON;
}

static pickrule_reason verdict_of_pace(pickrule_pace pace) {
    switch (pace) {
        case PICKRULE_PACE_NOW: return PICKRULE_NO_REASON;
        case PICKRULE_PACE_STOPPED: return PICKRULE_STOPPED;
        case PICKRULE_PACE_LIMITED: return PICKRULE_LIMITED;
        case PICKRULE_PACE_TOO_FAST: return PICKRULE_TOO_FAST;
        case PICKRULE_PACE_NO_ROOM: return PICKRULE_NO_ROOM;
        case PICKRULE_PACE_UNKNOWN: break;
    }
    return PICKRULE_NOT_MEASURED;
}

pickrule_reason pickrule_verdict(const pickrule_case *asked, const pickrule_rung *rung, pickrule_candidate candidate) {
    pickrule_vendor vendor = pickrule_vendor_of(asked->rows, rung->vendor);
    pickrule_reason reason = verdict_of_right(asked->question, candidate.right);
    if (reason == PICKRULE_NO_REASON) reason = verdict_of_login(asked->question, &vendor, rung, candidate.account);
    if (reason == PICKRULE_NO_REASON) reason = verdict_of_code(asked->question->code, &vendor, rung);
    return reason == PICKRULE_NO_REASON ? verdict_of_pace(candidate.account->pace) : reason;
}
