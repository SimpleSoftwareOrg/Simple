#include <stdbool.h>
#include <stdint.h>

#include "systems/house/cases/cases_file/cases_file_show.h"
#include "systems/house/cases/cases_export/src/cases_export_paper_parts.h"

static void put_told(const cases_export_paper_run *run, const char *label, core_str_t text) {
    if (text.len == 0u) return;
    rows_literal(cases_export_paper_row(run->paper), label);
    cases_export_paper_short(run->paper, text);
    cases_export_paper_end_row(run->paper);
}

static void put_authority(const cases_export_paper_run *run, const cases_file_outcome *outcome) {
    core_str_t text = cases_file_outcome_text(run->books->actions, outcome);
    if (text.len != (size_t)outcome->authority_bytes + outcome->reference_bytes) {
        cases_export_paper_line(run->paper, "WARNING: the authority and the reference were not kept.");
        return;
    }
    if (text.len == 0u) return;
    put_told(run, "Authority: ", (core_str_t){text.ptr, outcome->authority_bytes});
    put_told(run, "Reference: ", (core_str_t){text.ptr + outcome->authority_bytes, outcome->reference_bytes});
}

static void put_outcome(const cases_export_paper_run *run, const cases_file_link *link) {
    const cases_file_outcome *outcome = cases_file_outcome_of(run->books->actions, link->case_id, link->profile);
    rows *row = cases_export_paper_row(run->paper);
    if (outcome == NULL) {
        cases_export_paper_line(run->paper, "Outcome: none");
        return;
    }
    rows_literal(row, "Outcome: ");
    cases_file_show_put_outcome(row, outcome);
    cases_export_paper_end_row(run->paper);
    if (outcome->day != 0) {
        rows_literal(row, "Day of the outcome: ");
        cases_words_put_day(row, outcome->day);
        cases_export_paper_end_row(run->paper);
    }
    rows_literal(row, "Outcome set by: ");
    cases_export_paper_put_person(row, outcome->editor);
    cases_export_paper_end_row(run->paper);
    put_authority(run, outcome);
}

static void put_texts(const cases_export_paper_run *run, const cases_file_person_texts *texts) {
    cases_export_paper_line(run->paper, texts->description.len > 0u ? "Description:" : "Description: none");
    cases_export_paper_block(run->paper, texts->description);
    cases_export_paper_line(run->paper, texts->contacts.len > 0u ? "Contacts: kept in the tools, left out here" : "Contacts: none kept");
}

static void put_profile(const cases_export_paper_run *run, const cases_file_profile *found) {
    cases_file_person_texts texts = {0};
    rows_literal(cases_export_paper_row(run->paper), ", alias: ");
    if (found != NULL && cases_file_person_texts_of(run->books->people, found, &texts)) {
        cases_export_paper_short(run->paper, texts.alias);
        cases_export_paper_end_row(run->paper);
        put_texts(run, &texts);
    } else {
        cases_export_paper_line(run->paper, "WARNING: not kept");
    }
}

static bool put_person(const cases_export_paper_run *run, const cases_file_link *link) {
    const cases_file_profile *found = cases_file_profile_of(run->books->people, link->profile);
    rows *row = cases_export_paper_row(run->paper);
    if (found != NULL && found->erased != 0u) return false;
    rows_literal(row, "\nProfile ");
    cases_export_paper_put_count(row, link->profile);
    put_profile(run, found);
    rows_literal(row, "Role in the case: ");
    cases_file_show_put_role(row, link->role);
    cases_export_paper_end_row(run->paper);
    put_outcome(run, link);
    return true;
}

void cases_export_paper_put_people(const cases_export_paper_run *run) {
    const cases_people *people = run->books->people;
    uint32_t count = cases_file_bounded(people->link_count, CASES_FILE_LINKS);
    uint32_t shown = 0;
    uint32_t erased = 0;
    cases_export_paper_heading(run->paper, "PEOPLE");
    for (uint32_t index = 0; index < count; index++) {
        if (people->links[index].case_id != run->found->case_id) continue;
        *(put_person(run, &people->links[index]) ? &shown : &erased) += 1u;
    }
    if (shown == 0u) cases_export_paper_line(run->paper, "None.");
    if (erased == 0u) return;
    rows_literal(cases_export_paper_row(run->paper), "People whose data was erased and who are not shown here: ");
    cases_export_paper_put_count(cases_export_paper_row(run->paper), erased);
    cases_export_paper_end_row(run->paper);
}
