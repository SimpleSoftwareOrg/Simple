#include <stdint.h>
#include <string.h>

#include "lib/fmt/eutime/eutime.h"
#include "systems/house/cases/cases_export/src/cases_export_paper_parts.h"
#include "systems/house/cases/cases_words/cases_words.h"

enum { MICROS = 1000000, HOUR_SECONDS = 3600, TENS = 10 };

static void clear_row(cases_export_paper *paper) {
    paper->row = (rows){.bytes = paper->bytes, .capacity = sizeof paper->bytes};
}

void cases_export_paper_begin(cases_export_paper *paper, unsigned char *bytes, uint32_t capacity) {
    memset(paper, 0, sizeof *paper);
    paper->broken = !core_buf_init(&paper->out, (char *)bytes, capacity);
    clear_row(paper);
}

rows *cases_export_paper_row(cases_export_paper *paper) {
    return &paper->row;
}

void cases_export_paper_flush(cases_export_paper *paper) {
    if (paper->row.overflow) paper->broken = true;
    if (paper->row.used > 0u && !paper->row.overflow && rows_render(paper->bytes, paper->row.used, &paper->out) == ROWS_MALFORMED) {
        paper->broken = true;
    }
    clear_row(paper);
}

void cases_export_paper_end_row(cases_export_paper *paper) {
    cases_export_paper_flush(paper);
    core_buf_put_char(&paper->out, '\n');
}

void cases_export_paper_line(cases_export_paper *paper, const char *literal) {
    rows_literal(&paper->row, literal);
    cases_export_paper_end_row(paper);
}

void cases_export_paper_heading(cases_export_paper *paper, const char *literal) {
    cases_export_paper_line(paper, "");
    cases_export_paper_line(paper, literal);
    cases_export_paper_line(paper, "----------------------------------------");
}

void cases_export_paper_put_count(rows *row, uint64_t value) {
    rows_unsigned(row, CASES_WORDS_KEY_NUMBER, value);
}

void cases_export_paper_put_time(rows *row, int64_t time_us) {
    int32_t hours = eutime_offset_s(time_us / MICROS, CASES_WORDS_UTC_OFFSET_S) / HOUR_SECONDS;
    cases_words_put_time(row, time_us);
    rows_literal(row, hours < TENS ? " UTC+0" : " UTC+");
    rows_signed(row, CASES_WORDS_KEY_NUMBER, hours);
    rows_literal(row, ":00");
}

void cases_export_paper_put_person(rows *row, uint32_t person) {
    rows_literal(row, "person ");
    cases_export_paper_put_count(row, person);
}
