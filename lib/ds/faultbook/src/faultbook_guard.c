#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#include "lib/ds/faultbook/faultbook.h"
#include "lib/ds/faultbook/src/faultbook_internal.h"

static faultbook_rc must_lack_control(const faultbook_fault *row) {
    if (row == NULL) return FAULTBOOK_NO_SUCH_FAULT;
    return row->how == FAULTBOOK_BY_CONTROL ? FAULTBOOK_ALREADY_CLOSED : FAULTBOOK_YES;
}

static bool is_the_same(const faultbook_fault *row, const faultbook_fact *fact) {
    bool names_none = fact->check == 0 && row->control != FAULTBOOK_CONTROL_NOT_PROVEN;
    return row->answer == fact->answer && (names_none || row->check == fact->check);
}

faultbook_rc faultbook_choose(faultbook *book, const faultbook_fact *fact) {
    faultbook_fault *row = faultbook_row(book, fact->fault);
    faultbook_rc rc = must_lack_control(row);
    if (rc != FAULTBOOK_YES) return rc;
    if (row->kind == 0) return FAULTBOOK_NO_KIND;
    if (fact->answer == FAULTBOOK_NO_ANSWER || fact->answer > FAULTBOOK_REHEARSAL) return FAULTBOOK_INCOMPLETE;
    if (is_the_same(row, fact)) return FAULTBOOK_YES;
    row->answer = fact->answer;
    row->check = fact->check;
    row->control = FAULTBOOK_CONTROL_NOT_PROVEN;
    return FAULTBOOK_YES;
}

static bool is_a_check(faultbook_answer answer) {
    return answer == FAULTBOOK_LINE_IN_A_TEST || answer == FAULTBOOK_SMALLER_TEST || answer == FAULTBOOK_NEW_CHECK;
}

faultbook_rc faultbook_prove(faultbook *book, const faultbook_fact *fact) {
    faultbook_fault *row = faultbook_row(book, fact->fault);
    faultbook_rc rc = must_lack_control(row);
    if (rc != FAULTBOOK_YES) return rc;
    if (row->answer == FAULTBOOK_NO_ANSWER) return FAULTBOOK_NOTHING_CHOSEN;
    if (row->check != 0 && row->check != fact->check) return FAULTBOOK_OTHER_CHECK;
    if (fact->check == 0 && is_a_check(row->answer)) return FAULTBOOK_INCOMPLETE;
    row->check = fact->check;
    row->control = FAULTBOOK_CONTROL_PROVEN;
    if (row->how == FAULTBOOK_BY_EXCEPTION) faultbook_end(book, row, FAULTBOOK_BY_CONTROL, fact->day);
    return FAULTBOOK_YES;
}

faultbook_rc faultbook_excuse(faultbook *book, const faultbook_fact *fact) {
    faultbook_fault *row = faultbook_row(book, fact->fault);
    faultbook_rc rc = must_lack_control(row);
    if (rc != FAULTBOOK_YES) return rc;
    if (fact->yes == 0) return FAULTBOOK_NO_YES;
    if (fact->until_day == 0) return FAULTBOOK_NO_END;
    if (fact->day >= fact->until_day) return FAULTBOOK_ENDED;
    row->yes = fact->yes;
    row->until_day = fact->until_day;
    return FAULTBOOK_YES;
}
