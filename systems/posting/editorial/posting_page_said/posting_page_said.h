#ifndef SYSTEMS_POSTING_EDITORIAL_POSTING_PAGE_SAID_POSTING_PAGE_SAID_H
#define SYSTEMS_POSTING_EDITORIAL_POSTING_PAGE_SAID_POSTING_PAGE_SAID_H

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#include "lib/base/core/str.h"
#include "systems/posting/editorial/catalog/editorial_catalog.h"
#include "systems/posting/editorial/posting_columns/posting_columns.h"
#include "systems/posting/editorial/posting_lines/posting_lines.h"

typedef struct posting_page_said_pub_span {
    size_t start;
    size_t end;
    uint32_t revision;
    uint8_t pub_id[EDITORIAL_ID_BYTES];
    uint8_t valid;
    uint8_t reserved[3];
} posting_page_said_pub_span;

typedef struct posting_page_said_context {
    const posting_columns_show *show;
    const posting_columns_picture *pictures;
    const posting_columns_place *places;
    const uint8_t *place_says_ok;
    const uint8_t *event_id;
    uint32_t picture_written;
    uint32_t place_written;
    uint32_t place_rest;
    uint32_t reserved;
} posting_page_said_context;

typedef struct posting_page_said_out {
    posting_columns_note *notes;
    char *note_ids;
    size_t note_id_cap;
    uint32_t note_cap;
    uint32_t note_count;
    uint8_t overflow;
    uint8_t reserved[7];
} posting_page_said_out;

typedef struct posting_page_said_buf {
    char *data;
    size_t cap;
    size_t used;
} posting_page_said_buf;

__attribute__((warn_unused_result)) bool posting_page_said_place_says(core_str_t line, core_str_t address, posting_page_said_buf *dest);
__attribute__((warn_unused_result)) uint32_t posting_page_said_index_pubs(const posting_view_buf *sheet, posting_page_said_pub_span *spans, uint32_t cap);
void posting_page_said_walk(const posting_view_buf *sheet, const posting_page_said_context *ctx,
                            posting_page_said_out *out);
__attribute__((warn_unused_result)) char posting_page_upper_ascii(char letter);
__attribute__((warn_unused_result)) bool posting_page_said_starts(core_str_t text, const char *prefix);
__attribute__((warn_unused_result)) core_str_t posting_page_find_line(const posting_view_buf *sheet, const char *prefix);

#endif
