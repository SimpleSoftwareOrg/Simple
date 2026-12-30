#include <string.h>

#include "systems/posting/editorial/posting_sheets/tests/posting_sheets_kit.h"
#include "systems/posting/editorial/posting_view/tests/posting_view_show_kit.h"
#include "systems/posting/shared/posting_approval/posting_approval.h"

static posting_view_bench sheets_bench;
static posting_sheets_kit_pair sheets_pair;

static const posting_sheets_kit_same_cell PICTURE_CELLS[] = {{"id", "id"}, {"name", "name"}};
static const posting_sheets_kit_same_cell PLACE_CELLS[] = {{"id", "id"}, {"channel", "channel"}, {"state", "state"}, {"since", "since_at"}};
static const posting_sheets_kit_same_cell NOTE_CELLS[] = {{"id", "id"}, {"text", "text"}};

static const posting_sheets_kit_twin PICTURE_TWIN = {.cells = PICTURE_CELLS, .cell_count = 2u,
                                                     .sheet_shape = POSTING_SHEETS_SHAPE_PICTURE, .claude_shape = POSTING_COLUMNS_SHAPE_PICTURE};
static const posting_sheets_kit_twin PLACE_TWIN = {.cells = PLACE_CELLS, .cell_count = 4u,
                                                   .sheet_shape = POSTING_SHEETS_SHAPE_PLACE, .claude_shape = POSTING_COLUMNS_SHAPE_PLACE};
static const posting_sheets_kit_twin NOTE_TWIN = {.cells = NOTE_CELLS, .cell_count = 2u, .may_lack_rows = true,
                                                  .sheet_shape = POSTING_SHEETS_SHAPE_NOTE, .claude_shape = POSTING_COLUMNS_SHAPE_NOTE};

static void sheets_show(ctest_t *test, posting_view_show_kit_case which) {
    CHECK(test, posting_view_show_kit_open(&sheets_bench));
    posting_view_show_kit_seed(which);
    CHECK(test, posting_sheets_kit_post(&sheets_pair, POSTING_VIEW_SHOW_KIT_POST));
    CHECK_EQ_U64(test, sheets_pair.visits, 1u);
    CHECK(test, sheets_pair.sheet_bytes > 0u && sheets_pair.claude_bytes > 0u);
}

static void post_says_what_claude_says(ctest_t *test) {
    uint32_t pictures = 0u;
    uint32_t places = 0u;
    uint32_t notes = 0u;
    for (uint32_t which = SHOW_KIT_DRAFT_READY; which < SHOW_KIT_COUNT; which++) {
        if (which == SHOW_KIT_UNKNOWN_ID) continue;
        sheets_show(test, (posting_view_show_kit_case)which);
        if (which == SHOW_KIT_BEING_SENT || which == SHOW_KIT_WITHDRAWN_ONLINE) continue;
        CHECK_EQ_U64(test, posting_sheets_kit_same(test, &sheets_pair, &posting_sheets_kit_post_twin), 1u);
        pictures += posting_sheets_kit_same(test, &sheets_pair, &PICTURE_TWIN);
        places += posting_sheets_kit_same(test, &sheets_pair, &PLACE_TWIN);
        notes += posting_sheets_kit_same(test, &sheets_pair, &NOTE_TWIN);
    }
    CHECK(test, pictures >= 5u && places >= 20u && notes >= 5u);
}

static void a_post_in_the_air_is_being_sent_though_the_channel_was_stopped(ctest_t *test) {
    core_str_t state;
    sheets_show(test, SHOW_KIT_BEING_SENT);
    state = posting_sheets_kit_cell(&sheets_pair, POSTING_SHEETS_SHAPE_POST, 0u, "state");
    CHECK_EQ_MEM(test, state.ptr, state.len, "being_sent", 10u);
    CHECK(test, posting_sheets_kit_holds(sheets_pair.claude, sheets_pair.claude_bytes, "stopped"));
    CHECK(test, !posting_sheets_kit_holds(sheets_pair.sheet, sheets_pair.sheet_bytes, "takes no call"));
}

static void a_post_taken_back_that_nothing_deletes_is_still_online(ctest_t *test) {
    core_str_t state;
    sheets_show(test, SHOW_KIT_WITHDRAWN_ONLINE);
    state = posting_sheets_kit_cell(&sheets_pair, POSTING_SHEETS_SHAPE_POST, 0u, "state");
    CHECK_EQ_MEM(test, state.ptr, state.len, "still_online", 12u);
    CHECK(test, posting_sheets_kit_holds(sheets_pair.claude, sheets_pair.claude_bytes, "taken_back"));
}

static void what_was_not_read_is_named(ctest_t *test) {
    static const char *const names[] = {"title", "day", "starts", "prices"};
    sheets_show(test, SHOW_KIT_EVENT_REMOVED);
    CHECK_EQ_U64(test, posting_sheets_kit_count(&sheets_pair, POSTING_SHEETS_SHAPE_UNREAD), 4u);
    for (uint32_t row = 0u; row < sizeof names / sizeof names[0]; row++) {
        CHECK(test, core_str_eq(posting_sheets_kit_cell(&sheets_pair, POSTING_SHEETS_SHAPE_UNREAD, row, "what"), core_str_from_cstr(names[row])));
    }
    sheets_show(test, SHOW_KIT_DRAFT_READY);
    CHECK_EQ_U64(test, posting_sheets_kit_count(&sheets_pair, POSTING_SHEETS_SHAPE_UNREAD), 0u);
}

static bool sheets_dated(void) {
    const core_str_t note = core_str_from_cstr("date: ");
    const uint32_t notes = posting_sheets_kit_count(&sheets_pair, POSTING_SHEETS_SHAPE_NOTE);
    for (uint32_t row = 0u; row < notes; row++) {
        if (core_str_find(posting_sheets_kit_cell(&sheets_pair, POSTING_SHEETS_SHAPE_NOTE, row, "text"), note) != CORE_NPOS) return false;
    }
    return posting_sheets_kit_holds(sheets_pair.claude, sheets_pair.claude_bytes, "date: ") &&
           posting_sheets_kit_cell(&sheets_pair, POSTING_SHEETS_SHAPE_POST, 0u, "event_at").ptr != NULL;
}

static void a_post_without_event_shows_its_date_once(ctest_t *test) {
    posts_state *posts = posting_view_bench_posts();
    CHECK(test, posting_view_show_kit_open(&sheets_bench));
    posting_view_show_kit_seed(SHOW_KIT_DRAFT_READY);
    for (uint32_t slot = 0u; slot < POSTS_CAP; slot++) {
        posting_approval_mark_no_event(posts->entries[slot].event_id);
        posts->entries[slot].event_start_utc = 1800003600;
    }
    CHECK(test, posting_sheets_kit_post(&sheets_pair, POSTING_VIEW_SHOW_KIT_POST) && sheets_dated());
    CHECK(test, posting_sheets_kit_holds(sheets_pair.claude, sheets_pair.claude_bytes, "made without one"));
    CHECK(test, !posting_sheets_kit_holds(sheets_pair.sheet, sheets_pair.sheet_bytes, "made without one"));
    sheets_show(test, SHOW_KIT_DRAFT_READY);
    CHECK(test, !sheets_dated());
}

static void places_left_out_are_counted(ctest_t *test) {
    rows_data data;
    rows_place place = {0};
    sheets_show(test, SHOW_KIT_PUBS_17);
    CHECK(test, rows_data_open(&data, sheets_pair.sheet, sheets_pair.sheet_bytes, &posting_sheets_whole_table));
    CHECK(test, rows_data_next(&data, &place));
    CHECK_EQ_U64(test, posting_sheets_kit_count(&sheets_pair, POSTING_SHEETS_SHAPE_PLACE), 16u);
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

static void sheets_plant_refusals(const char *told) {
    publications_book *pubs = posting_view_bench_pubs();
    const size_t bytes = strlen(told);
    for (uint32_t slot = 0u; slot < PUBLICATIONS_CAP; slot++) {
        if (pubs->records[slot].state == 0u) continue;
        pubs->records[slot].state = EDITORIAL_PUB_FAILED_STATE;
        pubs->records[slot].mode = EDITORIAL_MODE_API;
        pubs->records[slot].text_bytes = (uint16_t)bytes;
        memcpy(pubs->texts[slot], told, bytes);
    }
}

static uint32_t sheets_places_hidden(void) {
    uint32_t count = 0u;
    for (uint32_t row = 0u; row < posting_sheets_kit_count(&sheets_pair, POSTING_SHEETS_SHAPE_PLACE); row++) {
        const core_str_t why = posting_sheets_kit_cell(&sheets_pair, POSTING_SHEETS_SHAPE_PLACE, row, "unsaid");
        count += core_str_eq(why, core_str_from_cstr("refused")) ? 1u : 0u;
    }
    return count + (core_str_eq(posting_sheets_kit_cell(&sheets_pair, POSTING_SHEETS_SHAPE_POST, 0u, "says_unsaid"), core_str_from_cstr("refused")) ? 1u : 0u);
}

static void a_number_in_a_refusal_is_not_shown(ctest_t *test) {
    uint32_t claude_tells = 0u;
    uint32_t places = 0u;
    for (uint32_t which = SHOW_KIT_DRAFT_READY; which < SHOW_KIT_COUNT; which++) {
        if (which == SHOW_KIT_UNKNOWN_ID) continue;
        CHECK(test, posting_view_show_kit_open(&sheets_bench));
        posting_view_show_kit_seed((posting_view_show_kit_case)which);
        sheets_plant_refusals("chat -1009876543210 not found");
        CHECK(test, posting_sheets_kit_post(&sheets_pair, POSTING_VIEW_SHOW_KIT_POST));
        claude_tells += posting_sheets_kit_holds(sheets_pair.claude, sheets_pair.claude_bytes, "1009876543210") ? 1u : 0u;
        CHECK(test, !posting_sheets_kit_holds(sheets_pair.sheet, sheets_pair.sheet_bytes, "1009876543210"));
        places += sheets_places_hidden();
    }
    CHECK_EQ_U64(test, claude_tells, 13u);
    CHECK(test, places >= claude_tells);
}

static const char *sheets_note_words;

static void sheets_set_text(const char *text) {
    posts_entry *entry = &posting_view_bench_posts()->entries[0];
    posting_content_post *held = &posting_view_bench_content()->posts[0];
    const size_t bytes = strlen(text);
    memcpy(posting_view_bench_posts()->texts[0], text, bytes);
    entry->text_bytes = (uint16_t)bytes;
    memcpy(held->text, text, bytes);
    held->text_bytes = (uint16_t)bytes;
    (void)posts_post_content_hash(posting_view_bench_posts(), entry->post_id, entry->content_hash);
}

static void sheets_show_text(ctest_t *test, posting_view_show_kit_case which, const char *text) {
    CHECK(test, posting_view_show_kit_open(&sheets_bench));
    posting_view_show_kit_seed(which);
    sheets_set_text(text);
    CHECK(test, posting_sheets_kit_post(&sheets_pair, POSTING_VIEW_SHOW_KIT_POST));
}

static uint32_t sheets_with(uint16_t shape, const char *name, const char *words) {
    uint32_t count = 0u;
    const uint32_t rows_there = posting_sheets_kit_count(&sheets_pair, shape);
    for (uint32_t row = 0u; row < rows_there; row++) {
        const core_str_t text = posting_sheets_kit_cell(&sheets_pair, shape, row, name);
        if (text.ptr != NULL && core_str_find(text, core_str_from_cstr(words)) != CORE_NPOS) count += 1u;
    }
    return count;
}

static uint32_t sheets_finds(const char *words) {
    return sheets_with(POSTING_SHEETS_SHAPE_FIND, "text", words);
}

static uint32_t sheets_notes(const char *words) {
    return sheets_with(POSTING_SHEETS_SHAPE_NOTE, "text", words);
}

static void a_post_for_a_yes_names_what_show_names(ctest_t *test) {
    sheets_show_text(test, SHOW_KIT_DRAFT_READY,
                     "a \xE2\x80\x93 b 000000000000 https://example.org/a some.one@example.org");
    CHECK_EQ_U64(test, sheets_finds("Look at 4 places before you say yes"), 1u);
    CHECK_EQ_U64(test, sheets_finds("A way to contact: \"000000000000\""), 1u);
    CHECK_EQ_U64(test, sheets_finds("A link: \"https://example.org/a\""), 1u);
    CHECK_EQ_U64(test, sheets_finds("A way to contact: \"some.one@example.org\""), 1u);
    CHECK_EQ_U64(test, sheets_finds("A long dash in \"a \xE2\x80\x93 b"), 1u);
    CHECK_EQ_U64(test, posting_sheets_kit_count(&sheets_pair, POSTING_SHEETS_SHAPE_FIND), 5u);
}

static void the_page_says_each_find_once(ctest_t *test) {
    sheets_show_text(test, SHOW_KIT_DRAFT_READY, "000000000000 https://example.org/a");
    CHECK_EQ_U64(test, sheets_notes("example.org/a"), 0u);
    CHECK_EQ_U64(test, sheets_notes("Look"), 0u);
    CHECK_EQ_U64(test, sheets_finds("example.org/a"), 1u);
}

static void a_post_that_show_names_nothing_for_has_no_look(ctest_t *test) {
    sheets_show_text(test, SHOW_KIT_REJECTED, "000000000000 https://example.org/a");
    CHECK_EQ_U64(test, posting_sheets_kit_count(&sheets_pair, POSTING_SHEETS_SHAPE_FIND), 0u);
    sheets_show_text(test, SHOW_KIT_DRAFT_READY, "Doors open at eight.");
    CHECK_EQ_U64(test, posting_sheets_kit_count(&sheets_pair, POSTING_SHEETS_SHAPE_FIND), 0u);
}

static char sheets_planted[POSTING_VIEW_SHOW_MAX];

static void sheets_fill_planted(rows *builder, const void *subject) {
    const posting_page_show_source *source = subject;
    posting_view_buf sheet = {.data = sheets_planted, .cap = sizeof sheets_planted};
    const posting_page_show_source planted = {.input = source->input, .sheet = &sheet, .room = source->room};
    posting_view_buf_cstr(&sheet, "the answer was ");
    posting_view_buf_cstr(&sheet, sheets_note_words);
    posting_view_buf_cstr(&sheet, "\n");
    posting_view_buf_raw(&sheet, source->sheet->data, source->sheet->used);
    posting_sheets_fill_whole(builder, &planted, &posting_sheets_kit_viewer, posting_sheets_kit_look_room());
}

static void sheets_check_hidden(ctest_t *test, const char *text, const char *held) {
    CHECK(test, posting_view_show_kit_open(&sheets_bench));
    posting_view_show_kit_seed(SHOW_KIT_DRAFT_READY);
    sheets_set_text(text);
    sheets_note_words = held;
    CHECK(test, posting_sheets_kit_post_as(&sheets_pair, POSTING_VIEW_SHOW_KIT_POST, sheets_fill_planted));
    CHECK_EQ_U64(test, sheets_notes(held), 0u);
    CHECK(test, sheets_with(POSTING_SHEETS_SHAPE_NOTE, "unsaid", "private") >= 1u);
    CHECK(test, sheets_finds(held) >= 1u);
}

static void a_number_a_key_or_an_answer_stays_hidden_when_the_text_holds_it(ctest_t *test) {
    sheets_check_hidden(test, "-1009876543210", "1009876543210");
    sheets_check_hidden(test, "@abcdefgh123456789012345678", "@abcdefgh123456789012345678");
    sheets_check_hidden(test, "https://example.org/a 000000000", "000000000");
}

static void unknown_post_is_not_there(ctest_t *test) {
    CHECK(test, posting_view_show_kit_open(&sheets_bench));
    posting_view_show_kit_seed(SHOW_KIT_DRAFT_READY);
    CHECK(test, !posting_sheets_kit_post(&sheets_pair, 99u));
    CHECK_EQ_U64(test, sheets_pair.visits, 0u);
}

CTEST_SUITE("posting_sheets_post",
            {"post_says_what_claude_says", post_says_what_claude_says},
            {"a_post_in_the_air_is_being_sent_though_the_channel_was_stopped", a_post_in_the_air_is_being_sent_though_the_channel_was_stopped},
            {"a_post_taken_back_that_nothing_deletes_is_still_online", a_post_taken_back_that_nothing_deletes_is_still_online},
            {"what_was_not_read_is_named", what_was_not_read_is_named},
            {"a_post_without_event_shows_its_date_once", a_post_without_event_shows_its_date_once},
            {"places_left_out_are_counted", places_left_out_are_counted},
            {"whole_text_is_there", whole_text_is_there},
            {"no_number_of_a_chat_and_no_address", no_number_of_a_chat_and_no_address},
            {"a_number_in_a_refusal_is_not_shown", a_number_in_a_refusal_is_not_shown},
            {"a_post_for_a_yes_names_what_show_names", a_post_for_a_yes_names_what_show_names},
            {"the_page_says_each_find_once", the_page_says_each_find_once},
            {"a_post_that_show_names_nothing_for_has_no_look", a_post_that_show_names_nothing_for_has_no_look},
            {"a_number_a_key_or_an_answer_stays_hidden_when_the_text_holds_it", a_number_a_key_or_an_answer_stays_hidden_when_the_text_holds_it},
            {"unknown_post_is_not_there", unknown_post_is_not_there})
