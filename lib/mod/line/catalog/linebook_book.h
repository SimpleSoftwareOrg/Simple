#ifndef LIB_MOD_LINE_CATALOG_LINEBOOK_BOOK_H
#define LIB_MOD_LINE_CATALOG_LINEBOOK_BOOK_H

#include <stdint.h>

#include "lib/mod/line/catalog/line_catalog.h"

enum { LINEBOOK_RESERVED_BYTES = 7 };

typedef struct linebook_row {
    uint32_t length;
    unsigned char text[LINE_TEXT_MOST];
} linebook_row;

typedef struct linebook_place {
    uint64_t came;
    uint64_t went;
    uint64_t taken;
    uint64_t opened;
    uint64_t faults;
    uint8_t refused;
    uint8_t reserved[LINEBOOK_RESERVED_BYTES];
    linebook_row rows[LINE_WAITING_MOST];
} linebook_place;

typedef struct linebook_state {
    linebook_place places[LINE_CONNECTIONS];
} linebook_state;

__attribute__((warn_unused_result)) const linebook_row *linebook_row_of(const linebook_place *place, uint64_t number);

void linebook_lines_on_opened(linebook_state *state, const ev_head *head, const line_opened *event);
void linebook_lines_on_in(linebook_state *state, const ev_head *head, const line_text *event, ev_bytes tail);
void linebook_lines_on_out(linebook_state *state, const ev_head *head, const line_text *event, ev_bytes tail);
void linebook_lines_on_taken(linebook_state *state, const ev_head *head, const line_taken *event);
void linebook_lines_on_refused(linebook_state *state, const ev_head *head, const line_refused *event);

#endif
