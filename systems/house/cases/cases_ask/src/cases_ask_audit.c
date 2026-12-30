#include <stdbool.h>
#include <stdint.h>

#include "lib/base/core/narrow.h"
#include "systems/house/cases/cases_ask/src/cases_ask_glue.h"

enum { AUDIT_KEYS = 7 };

static const char *const audit_keys[AUDIT_KEYS] = {"show", "case", "profile", "person", "from", "until", "offset"};

static void check_known(const cases_ask_run *run, const cases_audit_want *want) {
    if (args_failing(run->reader)) return;
    if (want->case_id != 0u && cases_keep_find(run->facts.book, want->case_id) == NULL) {
        cases_ask_outcome(run, CASES_SEEN_NOT_FOUND);
        cases_ask_fail_number(run->reader, "Not found: there never was a case ", want->case_id, ".");
        return;
    }
    if (want->profile == 0u || cases_file_profile_of(run->facts.people, want->profile) != NULL) return;
    cases_ask_outcome(run, CASES_SEEN_NOT_FOUND);
    cases_ask_fail_number(run->reader, "Not found: there never was a profile ", want->profile, ".");
}

void cases_ask_audit(const cases_ask_run *run) {
    cases_audit_trail list = {.roles = run->facts.roles, .audit = run->facts.audit};
    rows_reply reply = {.fill = cases_audit_fill_trail, .subject = &list};
    cases_ask_known(run, audit_keys, AUDIT_KEYS);
    cases_audit_read_trail(run->reader, &list);
    run->seen->case_id = list.want.case_id;
    run->seen->profile = list.want.profile;
    if (cases_ask_allowed(run, HOUSE_CASE_AUDIT)) check_known(run, &list.want);
    if (!args_failing(run->reader)) cases_audit_count_trail(&list);
    if (cases_ask_refused(run)) return;
    run->seen->items = core_at_most_u16(list.shown, CASES_WORDS_PAGE);
    cases_ask_reply(run, &reply);
}
