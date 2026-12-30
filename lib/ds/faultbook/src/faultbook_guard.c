#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#include "lib/ds/faultbook/faultbook.h"
#include "lib/ds/faultbook/src/faultbook_internal.h"

void faultbook_drop_answer(faultbook_fault *row, faultbook_control control) {
    row->answered = 0;
    row->check = 0;
    row->answer = FAULTBOOK_NO_ANSWER;
    row->made_in = (faultbook_item){0};
    row->control = control;
}

faultbook_rc faultbook_must_be_held(const faultbook_fault *row) {
    if (row == NULL) return FAULTBOOK_NO_SUCH_FAULT;
    return faultbook_is_over(row) ? FAULTBOOK_ALREADY_CLOSED : FAULTBOOK_YES;
}

static bool is_whole(const faultbook_fact *fact) {
    bool known = fact->answer != FAULTBOOK_NO_ANSWER && fact->answer <= FAULTBOOK_REHEARSAL;
    return known && fact->answered != 0 && fact->item.seq != 0;
}

faultbook_rc faultbook_choose(faultbook *book, const faultbook_fact *fact) {
    faultbook_fault *row = faultbook_row(book, fact->fault);
    faultbook_rc rc = faultbook_must_be_held(row);
    if (rc != FAULTBOOK_YES) return rc;
    if (row->kind == 0) return FAULTBOOK_NO_KIND;
    if (!is_whole(fact)) return FAULTBOOK_INCOMPLETE;
    row->answered = fact->answered;
    row->answer = fact->answer;
    row->check = fact->check;
    row->made_in = fact->item;
    row->control = FAULTBOOK_CONTROL_NOT_PROVEN;
    return FAULTBOOK_YES;
}

static bool is_a_check(faultbook_answer answer) {
    return answer == FAULTBOOK_LINE_IN_A_TEST || answer == FAULTBOOK_SMALLER_TEST || answer == FAULTBOOK_NEW_CHECK;
}

faultbook_rc faultbook_prove(faultbook *book, const faultbook_fact *fact) {
    faultbook_fault *row = faultbook_row(book, fact->fault);
    faultbook_rc rc = faultbook_must_be_held(row);
    if (rc != FAULTBOOK_YES) return rc;
    if (row->answer == FAULTBOOK_NO_ANSWER) return FAULTBOOK_NOTHING_CHOSEN;
    if (row->answered != fact->answered) return FAULTBOOK_OTHER_ANSWER;
    if (row->check != 0 && row->check != fact->check) return FAULTBOOK_OTHER_CHECK;
    if (fact->check == 0 && is_a_check(row->answer)) return FAULTBOOK_INCOMPLETE;
    row->check = fact->check;
    row->control = FAULTBOOK_CONTROL_PROVEN;
    return FAULTBOOK_YES;
}

faultbook_rc faultbook_excuse(faultbook *book, const faultbook_fact *fact) {
    faultbook_fault *row = faultbook_row(book, fact->fault);
    faultbook_rc rc = faultbook_must_be_held(row);
    if (rc != FAULTBOOK_YES) return rc;
    if (fact->yes == 0) return FAULTBOOK_NO_YES;
    if (fact->until_us == 0) return FAULTBOOK_NO_END;
    if (fact->now_us >= fact->until_us) return FAULTBOOK_ENDED;
    row->yes = fact->yes;
    row->until_us = fact->until_us;
    return FAULTBOOK_YES;
}
