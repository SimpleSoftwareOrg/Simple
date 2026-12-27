#include <stddef.h>
#include <stdint.h>

#include "ctest/ctest.h"
#include "systems/posting/editorial/posting_page_said/posting_page_said.h"

enum {
    SAID_EXTRA_UNIT_SHEET_ROOM = 81920,
    SAID_EXTRA_UNIT_NOTES_MAX = 40,
    SAID_EXTRA_UNIT_NOTE_ID_BYTES = 32
};

static posting_columns_note said_extra_unit_notes[SAID_EXTRA_UNIT_NOTES_MAX];
static char said_extra_unit_note_ids[SAID_EXTRA_UNIT_NOTES_MAX][SAID_EXTRA_UNIT_NOTE_ID_BYTES];
static char said_extra_unit_sheet[SAID_EXTRA_UNIT_SHEET_ROOM];
static posting_columns_show said_extra_unit_empty_show;

static void t_said_extra_walk_missing_args(ctest_t *test) {
    posting_page_said_out out = {.notes = said_extra_unit_notes,
                                 .note_ids = said_extra_unit_note_ids[0],
                                 .note_id_cap = SAID_EXTRA_UNIT_NOTE_ID_BYTES,
                                 .note_cap = SAID_EXTRA_UNIT_NOTES_MAX};
    posting_view_buf null_data = {.data = NULL, .cap = 16u, .used = 0u};
    posting_view_buf ok_sheet = {.data = said_extra_unit_sheet, .cap = sizeof said_extra_unit_sheet, .used = 0u};
    posting_page_said_context null_show = {.show = NULL};
    posting_page_said_context ok_ctx = {.show = &said_extra_unit_empty_show};
    posting_page_said_walk(NULL, &ok_ctx, &out);
    CHECK_EQ_U64(test, out.overflow, 1u);
    posting_page_said_walk(&null_data, &ok_ctx, &out);
    CHECK_EQ_U64(test, out.overflow, 1u);
    posting_page_said_walk(&ok_sheet, NULL, &out);
    CHECK_EQ_U64(test, out.overflow, 1u);
    posting_page_said_walk(&ok_sheet, &null_show, &out);
    CHECK_EQ_U64(test, out.overflow, 1u);
    posting_page_said_walk(&ok_sheet, &ok_ctx, &out);
    CHECK_EQ_U64(test, out.overflow, 0u);
    CHECK_EQ_U64(test, out.note_count, 0u);
}

CTEST_SUITE("posting_page_said_extra_unit",
            {"walk_missing_args", t_said_extra_walk_missing_args})
