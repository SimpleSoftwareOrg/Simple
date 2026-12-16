#ifndef SYSTEMS_HOUSE_CASES_CASES_EXPORT_SRC_CASES_EXPORT_PAPER_PARTS_H
#define SYSTEMS_HOUSE_CASES_CASES_EXPORT_SRC_CASES_EXPORT_PAPER_PARTS_H

#include <stdint.h>

#include "lib/base/core/str.h"
#include "systems/house/cases/cases_export/cases_export_paper.h"

typedef struct cases_export_paper_run {
    cases_export_paper *paper;
    const cases_export_paper_books *books;
    const cases_export_paper_ask *ask;
    const cases_keep_case *found;
} cases_export_paper_run;

rows *cases_export_paper_row(cases_export_paper *paper);
void cases_export_paper_flush(cases_export_paper *paper);
void cases_export_paper_end_row(cases_export_paper *paper);
void cases_export_paper_line(cases_export_paper *paper, const char *literal);
void cases_export_paper_heading(cases_export_paper *paper, const char *literal);
void cases_export_paper_short(cases_export_paper *paper, core_str_t text);
void cases_export_paper_block(cases_export_paper *paper, core_str_t text);
void cases_export_paper_hash(cases_export_paper *paper, const uint8_t hash[CASES_HASH_BYTES]);

void cases_export_paper_put_time(rows *row, int64_t time_us);
void cases_export_paper_put_person(rows *row, uint32_t person);
void cases_export_paper_put_count(rows *row, uint64_t value);

void cases_export_paper_put_head(const cases_export_paper_run *run);
void cases_export_paper_put_case(const cases_export_paper_run *run);
void cases_export_paper_put_people(const cases_export_paper_run *run);
void cases_export_paper_put_entries(const cases_export_paper_run *run);
void cases_export_paper_put_actions(const cases_export_paper_run *run);
void cases_export_paper_put_related(const cases_export_paper_run *run);
void cases_export_paper_put_files(const cases_export_paper_run *run);
void cases_export_paper_put_end(const cases_export_paper_run *run);

#endif
