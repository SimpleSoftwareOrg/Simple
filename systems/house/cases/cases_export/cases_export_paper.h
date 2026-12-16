#ifndef SYSTEMS_HOUSE_CASES_CASES_EXPORT_CASES_EXPORT_PAPER_H
#define SYSTEMS_HOUSE_CASES_CASES_EXPORT_CASES_EXPORT_PAPER_H

#include <stdbool.h>
#include <stdint.h>

#include "lib/base/core/buf.h"
#include "lib/mod/export/catalog/export_catalog.h"
#include "lib/view/rows/rows.h"
#include "systems/house/cases/cases_file/cases_file.h"
#include "systems/house/cases/cases_keep/cases_keep.h"
#include "systems/house/cases/cases_media/cases_media.h"

enum { CASES_EXPORT_PAPER_ROW_BYTES = 1024, CASES_EXPORT_PAPER_WIDTH = 88, CASES_EXPORT_PAPER_SHORT = 64 };

typedef struct cases_export_paper_books {
    const cases_book *book;
    const cases_text *text;
    const cases_people *people;
    const cases_entries *entries;
    const cases_actions *actions;
    const cases_media_book *media;
} cases_export_paper_books;

typedef struct cases_export_paper_ask {
    int64_t made_us;
    uint32_t case_id;
    uint32_t editor;
} cases_export_paper_ask;

typedef struct cases_export_paper {
    core_buf_t out;
    rows row;
    bool broken;
    uint8_t reserved[7];
    unsigned char bytes[CASES_EXPORT_PAPER_ROW_BYTES];
} cases_export_paper;

void cases_export_paper_begin(cases_export_paper *paper, unsigned char *bytes, uint32_t capacity);
uint8_t cases_export_paper_make(cases_export_paper *paper, const cases_export_paper_books *books, const cases_export_paper_ask *ask);

#endif
