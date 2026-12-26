#include <string.h>

#include "systems/posting/editorial/posting_sheets/tests/posting_sheets_kit.h"
#include "systems/posting/editorial/posting_view/tests/posting_view_show_kit.h"

static posting_view_bench sheets_bench;
static posting_sheets_kit_pair sheets_pair;

static const char *const PICTURE_LEFT_OUT[] = {"picture"};
static const char *const PLACE_LEFT_OUT[] = {"address", "version"};

static const posting_sheets_kit_twin PICTURE_TWIN = {.left_out = PICTURE_LEFT_OUT, .left_out_count = 1u,
                                                     .sheet_shape = POSTING_SHEETS_SHAPE_PICTURE, .claude_shape = POSTING_COLUMNS_SHAPE_PICTURE};
static const posting_sheets_kit_twin PLACE_TWIN = {.left_out = PLACE_LEFT_OUT, .left_out_count = 2u,
                                                   .sheet_shape = POSTING_SHEETS_SHAPE_PLACE, .claude_shape = POSTING_COLUMNS_SHAPE_PLACE};
static const posting_sheets_kit_twin NOTE_TWIN = {.sheet_shape = POSTING_SHEETS_SHAPE_NOTE, .claude_shape = POSTING_COLUMNS_SHAPE_NOTE};

static void sheets_show(ctest_t *test, posting_view_show_kit_case which) {
    CHECK(test, posting_view_show_kit_open(&sheets_bench));
    posting_view_show_kit_seed(which);
    CHECK(test, posting_sheets_kit_post(&sheets_pair, POSTING_VIEW_SHOW_KIT_POST));
    CHECK_EQ_U64(test, sheets_pair.visits, 1u);
    CHECK(test, sheets_pair.sheet_bytes > 0u && sheets_pair.claude_bytes > 0u);
}

static void tables_are_sound(ctest_t *test) {
    CHECK(test, rows_table_sound(&posting_sheets_waiting_table) && rows_table_sound(&posting_sheets_post_table));
    CHECK(test, rows_table_ids(&posting_sheets_waiting_table, POSTING_SHEETS_SHAPE_WAITING));
    for (uint32_t shape = POSTING_SHEETS_SHAPE_POST; shape <= POSTING_SHEETS_SHAPE_UNREAD; shape++) {
        CHECK(test, rows_table_ids(&posting_sheets_post_table, shape));
    }
}

static void post_says_what_claude_says(ctest_t *test) {
    uint32_t pictures = 0u;
    uint32_t places = 0u;
    uint32_t notes = 0u;
    for (uint32_t which = SHOW_KIT_DRAFT_READY; which < SHOW_KIT_COUNT; which++) {
        if (which == SHOW_KIT_UNKNOWN_ID) continue;
        sheets_show(test, (posting_view_show_kit_case)which);
        CHECK_EQ_U64(test, posting_sheets_kit_same(test, &sheets_pair, &posting_sheets_kit_post_twin), 1u);
        pictures += posting_sheets_kit_same(test, &sheets_pair, &PICTURE_TWIN);
        places += posting_sheets_kit_same(test, &sheets_pair, &PLACE_TWIN);
        notes += posting_sheets_kit_same(test, &sheets_pair, &NOTE_TWIN);
    }
    CHECK(test, pictures >= 5u && places >= 20u && notes >= 5u);
}

static void unread_is_a_sentence(ctest_t *test) {
    core_str_t words;
    sheets_show(test, SHOW_KIT_EVENT_REMOVED);
    CHECK_EQ_U64(test, posting_sheets_kit_count(&sheets_pair, &posting_sheets_post_table, POSTING_SHEETS_SHAPE_UNREAD), 4u);
    words = posting_sheets_kit_cell(&sheets_pair, POSTING_SHEETS_SHAPE_UNREAD, 0u, "text");
    CHECK_EQ_MEM(test, words.ptr, words.len, "The name of the event could not be read here.", 45u);
    words = posting_sheets_kit_cell(&sheets_pair, POSTING_SHEETS_SHAPE_UNREAD, 3u, "text");
    CHECK_EQ_MEM(test, words.ptr, words.len, "The prices could not be read in full here.", 42u);
    sheets_show(test, SHOW_KIT_DRAFT_READY);
    CHECK_EQ_U64(test, posting_sheets_kit_count(&sheets_pair, &posting_sheets_post_table, POSTING_SHEETS_SHAPE_UNREAD), 0u);
}

static void places_left_out_are_counted(ctest_t *test) {
    rows_data data;
    rows_place place = {0};
    sheets_show(test, SHOW_KIT_PUBS_17);
    CHECK(test, rows_data_open(&data, sheets_pair.sheet, sheets_pair.sheet_bytes, &posting_sheets_post_table));
    CHECK(test, rows_data_next(&data, &place));
    CHECK_EQ_U64(test, posting_sheets_kit_count(&sheets_pair, &posting_sheets_post_table, POSTING_SHEETS_SHAPE_PLACE), 16u);
    CHECK_EQ_U64(test, rows_data_rest(&data, place, POSTING_SHEETS_SHAPE_PLACE), 1u);
}

static void whole_text_is_there(ctest_t *test) {
    static char wanted[8193];
    core_str_t text;
    posting_view_show_kit_cyrillic(wanted);
    sheets_show(test, SHOW_KIT_CYRILLIC_8192);
    text = posting_sheets_kit_cell(&sheets_pair, POSTING_SHEETS_SHAPE_POST, 0u, "text");
    CHECK_EQ_MEM(test, text.ptr, text.len, wanted, 8192u);
}

static void no_number_of_a_chat_and_no_address(ctest_t *test) {
    static const char *const planted[] = {"1234567890", "post.example.test", "\"address\"", "content_hash"};
    uint32_t claude_tells = 0u;
    for (uint32_t which = SHOW_KIT_DRAFT_READY; which < SHOW_KIT_COUNT; which++) {
        if (which == SHOW_KIT_UNKNOWN_ID) continue;
        sheets_show(test, (posting_view_show_kit_case)which);
        claude_tells += posting_sheets_kit_holds(sheets_pair.claude, sheets_pair.claude_bytes, "post.example.test") ? 1u : 0u;
        for (uint32_t index = 0u; index < sizeof planted / sizeof planted[0]; index++) {
            CHECK(test, !posting_sheets_kit_holds(sheets_pair.sheet, sheets_pair.sheet_bytes, planted[index]));
        }
    }
    CHECK(test, claude_tells > 0u);
}

static void unknown_post_is_not_there(ctest_t *test) {
    CHECK(test, posting_view_show_kit_open(&sheets_bench));
    posting_view_show_kit_seed(SHOW_KIT_DRAFT_READY);
    CHECK(test, !posting_sheets_kit_post(&sheets_pair, 99u));
    CHECK_EQ_U64(test, sheets_pair.visits, 0u);
}

CTEST_SUITE("posting_sheets_post",
            {"tables_are_sound", tables_are_sound},
            {"post_says_what_claude_says", post_says_what_claude_says},
            {"unread_is_a_sentence", unread_is_a_sentence},
            {"places_left_out_are_counted", places_left_out_are_counted},
            {"whole_text_is_there", whole_text_is_there},
            {"no_number_of_a_chat_and_no_address", no_number_of_a_chat_and_no_address},
            {"unknown_post_is_not_there", unknown_post_is_not_there})
