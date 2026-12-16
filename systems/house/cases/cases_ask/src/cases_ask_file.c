#include <stdint.h>

#include "systems/house/cases/cases_ask/src/cases_ask_glue.h"

void cases_ask_put_file(rows *builder, const cases_ask_run *run, const cases_keep_case *found) {
    cases_file_viewer viewer = cases_ask_viewer(run);
    cases_file_show_case shown = {.viewer = &viewer, .actions = run->facts.actions, .roles = run->facts.roles, .case_id = found->case_id};
    cases_file_show_put_case(builder, &shown);
    rows_begin(builder, CASES_ASK_SHAPE_LINE);
    rows_literal(builder, "Entries: ");
    rows_unsigned(builder, CASES_ASK_KEY_NUMBER, cases_file_entry_count(run->facts.entries, found->case_id));
    rows_literal(builder, "; list_case_entries shows them.\n");
    cases_media_show_files(builder, run->facts.media, run->facts.roles, found->case_id);
}
