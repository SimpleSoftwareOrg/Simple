#ifndef SYSTEMS_POSTING_EDITORIAL_POSTING_SHEETS_TESTS_POSTING_SHEETS_KIT_H
#define SYSTEMS_POSTING_EDITORIAL_POSTING_SHEETS_TESTS_POSTING_SHEETS_KIT_H

#include <stdbool.h>
#include <stdint.h>

#include "ctest/ctest.h"
#include "systems/posting/editorial/posting_sheets/posting_sheets.h"
#include "systems/posting/editorial/posting_view/tests/posting_view_bench.h"

typedef struct posting_sheets_kit_pair {
    unsigned char sheet[ROWS_TAIL_MAX];
    unsigned char claude[ROWS_TAIL_MAX];
    uint32_t sheet_bytes;
    uint32_t claude_bytes;
    uint32_t visits;
} posting_sheets_kit_pair;

typedef struct posting_sheets_kit_twin {
    const char *const *left_out;
    const char *skipped;
    uint32_t left_out_count;
    uint16_t sheet_shape;
    uint16_t claude_shape;
} posting_sheets_kit_twin;

extern const posting_sheets_viewer posting_sheets_kit_viewer;
text_look_out *posting_sheets_kit_look_room(void);
extern const posting_sheets_kit_twin posting_sheets_kit_list_twin;
extern const posting_sheets_kit_twin posting_sheets_kit_planned_twin;
extern const posting_sheets_kit_twin posting_sheets_kit_not_sent_twin;
extern const posting_sheets_kit_twin posting_sheets_kit_post_twin;

void posting_sheets_kit_list(posting_sheets_kit_pair *pair, const uint8_t *after, uint32_t rows);
void posting_sheets_kit_write(posting_sheets_kit_pair *pair, const void *source, rows_fill_fn sheet, rows_fill_fn claude);
bool posting_sheets_kit_post(posting_sheets_kit_pair *pair, uint32_t number);
bool posting_sheets_kit_post_as(posting_sheets_kit_pair *pair, uint32_t number, rows_fill_fn sheet);
uint32_t posting_sheets_kit_same(ctest_t *test, const posting_sheets_kit_pair *pair, const posting_sheets_kit_twin *twin);
uint32_t posting_sheets_kit_count(const posting_sheets_kit_pair *pair, const rows_table *table, uint16_t shape);
core_str_t posting_sheets_kit_cell(const posting_sheets_kit_pair *pair, uint16_t shape, uint32_t row, const char *name);
bool posting_sheets_kit_holds(const unsigned char *bytes, uint32_t used, const char *words);

#endif
