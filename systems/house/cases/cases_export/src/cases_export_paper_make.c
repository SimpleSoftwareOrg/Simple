#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#include "systems/house/cases/cases_export/src/cases_export_paper_parts.h"
#include "systems/house/cases/cases_words/cases_words.h"

static const char utf8_mark[] = "\xEF\xBB\xBF";
static const char *const reading_lines[] = {
    "READ THIS FIRST",
    "- Read the whole file before you give it to anybody. What people wrote is copied as it is,",
    "  and nothing can check it for real names.",
    "- Contacts are left out. The people of the case appear under the alias they have in the tools.",
    "- Staff appear as \"person\" and a number.",
    "- If the police ask for contacts or for the name of a member of staff, an owner can look them",
    "  up in the tools.",
    "- Files are listed, not included. Their SHA-256 proves that a copy handed over later is the same.",
    "- The time of an entry is when it was written down. When something happened is in its text.",
    "- People wrote the titles, aliases, authorities, references and every line that begins with |.",
    "  |+ continues a line that was too long for the page.",
    "- The file is complete only if its last line says END OF CASE EXPORT.",
};

static uint64_t lost(const cases_export_paper_books *books) {
    return (uint64_t)books->book->unapplied + books->text->dropped + books->people->dropped + books->entries->dropped +
           books->actions->dropped + books->media->dropped;
}

static void put_reading(const cases_export_paper_run *run) {
    cases_export_paper_line(run->paper, "");
    for (uint32_t index = 0; index < sizeof reading_lines / sizeof reading_lines[0]; index++) cases_export_paper_line(run->paper, reading_lines[index]);
    if (lost(run->books) == 0u) return;
    cases_export_paper_line(run->paper, "- WARNING: the case files could not keep every record, so something may be missing here.");
}

void cases_export_paper_put_head(const cases_export_paper_run *run) {
    rows *row = cases_export_paper_row(run->paper);
    core_buf_put_str(&run->paper->out, core_str_from_cstr(utf8_mark));
    rows_literal(row, "CASE EXPORT ");
    cases_words_put_number(row, run->found->number);
    cases_export_paper_end_row(run->paper);
    cases_export_paper_line(run->paper, "========================================");
    rows_literal(row, "Case number: ");
    cases_words_put_number(row, run->found->number);
    rows_literal(row, " (in the tools: case ");
    cases_export_paper_put_count(row, run->found->case_id);
    rows_literal(row, ")\nMade: ");
    cases_export_paper_put_time(row, run->ask->made_us);
    rows_literal(row, "\nMade by: ");
    cases_export_paper_put_person(row, run->ask->editor);
    cases_export_paper_end_row(run->paper);
    put_reading(run);
}

static uint32_t lines_of(const cases_export_paper *paper) {
    core_str_t text = core_buf_str(&paper->out);
    uint32_t lines = 0;
    for (size_t place = 0; place < text.len; place++) lines += text.ptr[place] == '\n' ? 1u : 0u;
    return lines;
}

void cases_export_paper_put_end(const cases_export_paper_run *run) {
    rows *row = cases_export_paper_row(run->paper);
    uint32_t last = 0;
    cases_export_paper_line(run->paper, "");
    last = lines_of(run->paper) + 1u;
    rows_literal(row, "END OF CASE EXPORT ");
    cases_words_put_number(row, run->found->number);
    rows_literal(row, ", line ");
    cases_export_paper_put_count(row, last);
    rows_literal(row, " of ");
    cases_export_paper_put_count(row, last);
    cases_export_paper_end_row(run->paper);
}

static uint8_t ended(const cases_export_paper *paper) {
    if (paper->broken) return EXPORT_DISK;
    return core_buf_overflow(&paper->out) ? EXPORT_TOO_BIG : EXPORT_OK;
}

uint8_t cases_export_paper_make(cases_export_paper *paper, const cases_export_paper_books *books, const cases_export_paper_ask *ask) {
    cases_export_paper_run run = {.paper = paper, .books = books, .ask = ask, .found = cases_keep_find(books->book, ask->case_id)};
    if (run.found == NULL || run.found->erased != 0u) return EXPORT_NO_CASE;
    cases_export_paper_put_head(&run);
    cases_export_paper_put_case(&run);
    cases_export_paper_put_people(&run);
    cases_export_paper_put_entries(&run);
    cases_export_paper_put_actions(&run);
    cases_export_paper_put_related(&run);
    cases_export_paper_put_files(&run);
    cases_export_paper_put_end(&run);
    return ended(paper);
}
