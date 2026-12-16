#include <stdbool.h>
#include <stdint.h>

#include "systems/house/cases/cases_export/src/cases_export_paper_parts.h"
#include "systems/house/cases/cases_words/cases_words.h"

static const char *const reason_words[] = {"unknown", "legal evidence", "stated by an owner"};
static const char *const source_words[] = {"unknown", "staff", "a guest", "a camera", "an authority", "another source"};

static void put_facts(const cases_export_paper_run *run) {
    const cases_keep_case *found = run->found;
    rows *row = cases_export_paper_row(run->paper);
    rows_literal(row, "Status: ");
    cases_words_put_status(row, found->status);
    cases_export_paper_end_row(run->paper);
    rows_literal(row, "Place: ");
    cases_words_put_place(row, found->place);
    cases_export_paper_end_row(run->paper);
    rows_literal(row, "Club night of: ");
    if (found->night == 0) rows_literal(row, "not given");
    if (found->night != 0) cases_words_put_day(row, found->night);
    cases_export_paper_end_row(run->paper);
    rows_literal(row, "Reason for keeping: ");
    rows_literal(row, reason_words[found->reason <= CASES_REASON_STATED ? found->reason : 0u]);
    cases_export_paper_end_row(run->paper);
}

static void put_handling(const cases_export_paper_run *run) {
    const cases_keep_case *found = run->found;
    rows *row = cases_export_paper_row(run->paper);
    rows_literal(row, "Opened: ");
    cases_export_paper_put_time(row, found->opened_us);
    rows_literal(row, " by ");
    cases_export_paper_put_person(row, found->opener);
    cases_export_paper_end_row(run->paper);
    rows_literal(row, "Case data last changed: ");
    cases_export_paper_put_time(row, found->changed_us);
    rows_literal(row, " by ");
    cases_export_paper_put_person(row, found->editor);
    cases_export_paper_end_row(run->paper);
    if (found->assignee == 0u) return;
    rows_literal(row, "Assigned to: ");
    cases_export_paper_put_person(row, found->assignee);
    cases_export_paper_end_row(run->paper);
}

void cases_export_paper_put_case(const cases_export_paper_run *run) {
    cases_keep_texts texts = {0};
    cases_export_paper_heading(run->paper, "THE CASE");
    if (!cases_keep_text_of(run->books->text, run->found, &texts)) {
        cases_export_paper_line(run->paper, "WARNING: the title and the description were not kept.");
    }
    rows_literal(cases_export_paper_row(run->paper), "Title: ");
    cases_export_paper_short(run->paper, texts.title);
    cases_export_paper_end_row(run->paper);
    put_facts(run);
    put_handling(run);
    cases_export_paper_line(run->paper, texts.description.len > 0u ? "Description:" : "Description: none");
    cases_export_paper_block(run->paper, texts.description);
}

static void put_entry(const cases_export_paper_run *run, const cases_file_entry *entry) {
    core_str_t text = cases_file_entry_text(run->books->entries, entry);
    rows *row = cases_export_paper_row(run->paper);
    rows_literal(row, "\nEntry ");
    cases_export_paper_put_count(row, entry->entry);
    rows_literal(row, ", written down ");
    cases_export_paper_put_time(row, entry->at_us);
    rows_literal(row, " by ");
    cases_export_paper_put_person(row, entry->recorder);
    rows_literal(row, ", source: ");
    rows_literal(row, source_words[entry->source <= CASES_SOURCE_OTHER ? entry->source : 0u]);
    cases_export_paper_end_row(run->paper);
    if (text.len != entry->text_bytes) cases_export_paper_line(run->paper, "WARNING: the text of this entry was not kept.");
    cases_export_paper_block(run->paper, text);
}

void cases_export_paper_put_entries(const cases_export_paper_run *run) {
    const cases_entries *entries = run->books->entries;
    uint32_t count = cases_file_bounded(entries->count, CASES_FILE_ENTRIES);
    uint32_t shown = cases_file_entry_count(entries, run->found->case_id);
    rows *row = cases_export_paper_row(run->paper);
    cases_export_paper_heading(run->paper, "ENTRIES, THE OLDEST FIRST");
    rows_literal(row, "Entries: ");
    cases_export_paper_put_count(row, shown);
    cases_export_paper_end_row(run->paper);
    for (uint32_t index = 0; index < count; index++) {
        if (entries->entries[index].case_id == run->found->case_id) put_entry(run, &entries->entries[index]);
    }
}
