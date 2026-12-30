#include <stdbool.h>
#include <stdint.h>
#include <string.h>

#include "ctest/ctest.h"
#include "systems/posting/editorial/posting_page_said/posting_page_said.h"

enum {
    SAID_UNIT_SHEET_ROOM = 24576,
    SAID_UNIT_NOTES_MAX = 40,
    SAID_UNIT_NOTE_ID_BYTES = 32
};

static posting_parts said_unit_parts;
static char said_unit_sheet[SAID_UNIT_SHEET_ROOM];
static posting_columns_note said_unit_notes[SAID_UNIT_NOTES_MAX];
static char said_unit_note_ids[SAID_UNIT_NOTES_MAX][SAID_UNIT_NOTE_ID_BYTES];
static posting_columns_show said_unit_empty_show;
static posting_page_said_pub_span said_unit_spans[16];
static char said_unit_says_out[512];

static void t_said_hostile_shapes(ctest_t *test) {
    posting_view_buf sheet = {.data = said_unit_sheet, .cap = sizeof said_unit_sheet, .parts = &said_unit_parts};
    posting_page_said_out out = {.notes = said_unit_notes, .note_ids = said_unit_note_ids[0],
                                 .note_id_cap = SAID_UNIT_NOTE_ID_BYTES, .note_cap = SAID_UNIT_NOTES_MAX};
    posting_page_said_context ctx = {.show = &said_unit_empty_show};
    memset(said_unit_sheet, '|', 8192u);
    sheet.used = 8192u;
    posting_page_said_walk(&sheet, &ctx, &out);
    CHECK_EQ_U64(test, out.note_count, 1u);
    memset(said_unit_sheet, '\n', 8192u);
    sheet.used = 8192u;
    posting_page_said_walk(&sheet, &ctx, &out);
    CHECK_EQ_U64(test, out.note_count, 0u);
    memcpy(said_unit_sheet, "pub ", 4u);
    for (size_t offset = 4u; offset + 4u <= 8192u; offset += 4u) {
        memcpy(said_unit_sheet + offset, "pub ", 4u);
    }
    sheet.used = 8192u;
    CHECK_EQ_U64(test, posting_page_said_index_pubs(&sheet, said_unit_spans, 16u), 0u);
    posting_page_said_walk(&sheet, &ctx, &out);
    CHECK_EQ_U64(test, out.note_count, 1u);
}

static const char *const said_unit_pub_lines[10] = {
    "pub 0123456789abcdef0123456789abcdef rev=1 ch=1 state=live confirmed=1",
    "pub 0123456789abcdef0123456789abcdef rev=1 ch=1 state=live confirmed=0",
    "pub 0123456789abcdef0123456789abcdef rev=1 ch=1 state=live confirmed=0 note=not yet seen online, look there",
    "pub 0123456789abcdef0123456789abcdef rev=1 ch=1 state=live confirmed=0 note=in review by Google, not yet seen online",
    "pub 0123456789abcdef0123456789abcdef rev=1 ch=1 state=withdrawn follow=withdrawn",
    "pub 0123456789abcdef0123456789abcdef rev=1 ch=1 state=gone, the message is no longer on the channel",
    "pub 0123456789abcdef0123456789abcdef rev=1 ch=1 state=failed, remote refused id=0123456789abcdef0123456789abcdef",
    "pub 0123456789abcdef0123456789abcdef rev=1 ch=1 state=waits_person action=manual_posted",
    "pub 0123456789abcdef0123456789abcdef rev=1 ch=1 state=live confirmed=1 superseded=1",
    "pub 0123456789abcdef0123456789abcdef rev=1 ch=1 state=unknown action=none superseded=1",
};
static const char *const said_unit_pub_words[10] = {
    "live, seen online",
    "live, no look has seen it online",
    "live, not yet seen online, look there",
    "live, in review by Google, not yet seen online",
    "withdrawn",
    "gone, the message is no longer on the channel",
    "failed, remote refused id ",
    "waits person, next manual posted",
    "live, seen online, superseded",
    "unknown, superseded",
};

static void t_said_place_says_all_forms(ctest_t *test) {
    for (size_t idx = 0u; idx < 10u; idx++) {
        posting_page_said_buf out = {.data = said_unit_says_out, .cap = sizeof said_unit_says_out};
        CHECK(test, posting_page_said_place_says(core_str_from_cstr(said_unit_pub_lines[idx]), (core_str_t){NULL, 0u}, &out));
        CHECK_EQ_MEM(test, out.data, out.used, said_unit_pub_words[idx], strlen(said_unit_pub_words[idx]));
        for (size_t pos = 0u; pos < out.used; pos++) {
            CHECK(test, out.data[pos] != '=');
        }
    }
}

CTEST_SUITE("posting_page_said_unit",
            {"place_says_all_forms", t_said_place_says_all_forms},
            {"hostile_shapes", t_said_hostile_shapes})
