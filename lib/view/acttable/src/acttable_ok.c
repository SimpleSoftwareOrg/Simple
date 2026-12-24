#include <stddef.h>

#include "lib/view/acttable/src/acttable_internal.h"

static const uint32_t g_anybody = ACTTABLE_PEOPLE | ACTTABLE_PROGRAMS;

static acttable_problem act_problem(const acttable_row *row) {
    if (row->level == ACTTABLE_NORMAL) return row->act == 0 ? ACTTABLE_FINE : ACTTABLE_E_LEVEL;
    if (row->level == ACTTABLE_TOUCH) return acttable_level_of(row->act) == ACTTABLE_TOUCH ? ACTTABLE_FINE : ACTTABLE_E_ACT;
    if (row->level != ACTTABLE_BY_REACH) return ACTTABLE_E_LEVEL;
    if (row->act != ACTS_NEW_VERSION) return ACTTABLE_E_REACH;
    return row->question == ACTTABLE_LIVE_ONLY_FOR_YOU ? ACTTABLE_FINE : ACTTABLE_E_QUESTION;
}

static bool belongs_to_no_question(const acttable_row *row) {
    bool standing = row->level == ACTTABLE_TOUCH && row->act == ACTS_STANDING_YES;
    return row->question == ACTTABLE_NO_QUESTION && (standing || row->level == ACTTABLE_NORMAL);
}

static acttable_problem right_problem(const acttable_row *row) {
    bool open = row->level == ACTTABLE_NORMAL && row->question == ACTTABLE_NO_QUESTION;
    if (!open && (row->who & ACTTABLE_PROGRAMS) != 0) return ACTTABLE_E_PROGRAM;
    if (belongs_to_no_question(row)) return ACTTABLE_FINE;
    const acttable_rule *rule = acttable_rule_of(row->question, row->level == ACTTABLE_TOUCH ? row->act : 0);
    if (rule == NULL) return ACTTABLE_E_QUESTION;
    return row->who == rule->who ? ACTTABLE_FINE : ACTTABLE_E_RIGHT;
}

acttable_problem acttable_row_problem(const acttable_row *row) {
    if (!acttable_named(row->name)) return ACTTABLE_E_NAME;
    if (row->event == 0) return ACTTABLE_E_EVENT;
    if (row->who == 0 || (row->who & ~g_anybody) != 0) return ACTTABLE_E_WHO;
    acttable_problem problem = act_problem(row);
    return problem == ACTTABLE_FINE ? right_problem(row) : problem;
}

bool acttable_ok(const acttable *table, acttable_fault *fault) {
    *fault = (acttable_fault){0};
    if (table->rows == NULL && table->count != 0) fault->problem = ACTTABLE_E_ROWS;
    for (uint32_t index = 0; index < table->count && fault->problem == ACTTABLE_FINE; index++) {
        const acttable_row *row = &table->rows[index];
        fault->problem = acttable_row_problem(row);
        if (fault->problem == ACTTABLE_FINE && acttable_find(table, row->name) != row) fault->problem = ACTTABLE_E_TWICE;
        if (fault->problem != ACTTABLE_FINE) fault->row = index;
    }
    return fault->problem == ACTTABLE_FINE;
}
