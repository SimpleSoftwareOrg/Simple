#include <string.h>

#include "systems/posting/editorial/posting_sheets/src/posting_sheets_internal.h"
#include "systems/posting/editorial/posting_sheets/tests/posting_sheets_kit.h"

enum { CELLS_BITS = 13, CELLS_LONG = POSTING_COLUMNS_TEXT_MAX_BYTES + 1 };

static posting_sheets_kit_pair cells_pair;
static char cells_long[CELLS_LONG];
static posting_columns_show cells_shown;
static posting_columns_waiting cells_waiting;

static posting_columns_item cells_item(void) {
    posting_columns_item item = {.title = core_str_from_cstr("Quiz night"), .channel = core_str_from_cstr("Telegram"),
                                 .leaves_words = core_str_from_cstr("Friday at 18:00"),
                                 .needs = core_str_from_cstr("a picture"), .step = core_str_from_cstr("Tell Claude"), .leaves = 1800000100, .night = 20833,
                                 .has_item_id = 1u, .has_post_id = 1u, .has_night = 1u, .state = POSTING_COLUMNS_STATE_NEEDS_YES, .test = 1u};
    memset(item.item_id, 0xa5, sizeof item.item_id);
    memset(item.post_id, 0x5a, sizeof item.post_id);
    return item;
}

static posting_columns_show cells_post(uint32_t unread) {
    return (posting_columns_show){.item = cells_item(), .prices = core_str_from_cstr("Entry 10"), .button = core_str_from_cstr("Tickets"),
                                  .text = core_str_from_cstr("First line\nSecond line"), .state_says = core_str_from_cstr("It waits."),
                                  .starts = 1800003600, .ends = 1800007200, .day = 20833, .has_day = 1u, .unread = unread};
}

static void cells_fill_post(rows *builder, const void *subject) {
    posting_sheets_put_post(builder, subject);
}

static void cells_fill_show(rows *builder, const void *subject) {
    posting_columns_put_show(builder, subject);
}

static void cells_fill_waiting(rows *builder, const void *subject) {
    posting_sheets_put_waiting(builder, subject);
}

static void cells_fill_planned(rows *builder, const void *subject) {
    posting_sheets_put_planned(builder, subject);
}

static void cells_fill_not_sent(rows *builder, const void *subject) {
    posting_sheets_put_not_sent(builder, subject);
}

static void cells_fill_claude(rows *builder, const void *subject) {
    posting_columns_put_waiting(builder, subject);
}

static void cells_fill_unread(rows *builder, const void *subject) {
    const uint32_t *unread = subject;
    rows_begin(builder, POSTING_SHEETS_SHAPE_POST);
    posting_sheets_put_unread(builder, *unread);
}

static void cells_check_post(ctest_t *test, const posting_columns_show *post) {
    posting_sheets_kit_write(&cells_pair, post, cells_fill_post, cells_fill_show);
    CHECK_EQ_U64(test, posting_sheets_kit_same(test, &cells_pair, &posting_sheets_kit_post_twin), 1u);
}

static void unread_cells_stay_empty(ctest_t *test) {
    cells_shown = cells_post(0u);
    cells_check_post(test, &cells_shown);
    CHECK(test, posting_sheets_kit_cell(&cells_pair, POSTING_SHEETS_SHAPE_POST, 0u, "button").ptr != NULL);
    for (uint32_t bit = 0u; bit < CELLS_BITS; bit++) {
        cells_shown = cells_post(1u << bit);
        cells_check_post(test, &cells_shown);
    }
    cells_shown = cells_post(0u);
    cells_shown.prices = (core_str_t){"Entry 10\nPack 50", 16u};
    cells_check_post(test, &cells_shown);
}

static void too_long_text_is_not_cut(ctest_t *test) {
    cells_shown = cells_post(0u);
    memset(cells_long, 'a', sizeof cells_long);
    cells_shown.text = (core_str_t){cells_long, sizeof cells_long - 1u};
    cells_check_post(test, &cells_shown);
    CHECK_EQ_U64(test, posting_sheets_kit_cell(&cells_pair, POSTING_SHEETS_SHAPE_POST, 0u, "text").len, POSTING_COLUMNS_TEXT_MAX_BYTES);
    cells_shown.text.len = sizeof cells_long;
    cells_check_post(test, &cells_shown);
    CHECK(test, posting_sheets_kit_cell(&cells_pair, POSTING_SHEETS_SHAPE_POST, 0u, "text").ptr == NULL);
}

static void planted_words_stay_away(ctest_t *test) {
    static const char planted[] = "PLANTED -1001234567890 key@club.example.test";
    const core_str_t secret = core_str_from_cstr(planted);
    cells_shown = cells_post(0u);
    cells_shown.goes_to = secret;
    cells_shown.written = secret;
    cells_shown.deed_words = secret;
    cells_shown.hash = secret;
    cells_shown.item.picture = secret;
    cells_shown.item.lang = secret;
    posting_sheets_kit_write(&cells_pair, &cells_shown, cells_fill_post, cells_fill_show);
    CHECK(test, posting_sheets_kit_holds(cells_pair.claude, cells_pair.claude_bytes, "PLANTED"));
    CHECK(test, !posting_sheets_kit_holds(cells_pair.sheet, cells_pair.sheet_bytes, "PLANTED"));
    cells_waiting = (posting_columns_waiting){.item = cells_shown.item, .beginning = core_str_from_cstr("First line")};
    cells_waiting.item.step = secret;
    cells_waiting.item.leaves_words = secret;
    posting_sheets_kit_write(&cells_pair, &cells_waiting, cells_fill_waiting, cells_fill_claude);
    CHECK(test, posting_sheets_kit_holds(cells_pair.claude, cells_pair.claude_bytes, "PLANTED"));
    CHECK(test, !posting_sheets_kit_holds(cells_pair.sheet, cells_pair.sheet_bytes, "PLANTED"));
}

static bool cells_hide(const char *words) {
    cells_shown = cells_post(0u);
    cells_waiting = (posting_columns_waiting){.item = cells_shown.item, .beginning = core_str_from_cstr("First line")};
    cells_waiting.item.needs = core_str_from_cstr(words);
    posting_sheets_kit_write(&cells_pair, &cells_waiting, cells_fill_not_sent, cells_fill_claude);
    return !posting_sheets_kit_holds(cells_pair.sheet, cells_pair.sheet_bytes, words) &&
           posting_sheets_kit_holds(cells_pair.sheet, cells_pair.sheet_bytes, "Refused by the channel. Ask Claude what the channel answered.");
}

static void long_numbers_and_mail_addresses_are_not_shown(ctest_t *test) {
    CHECK(test, cells_hide("chat -1001234567890 not found"));
    CHECK(test, cells_hide("123456789"));
    CHECK(test, cells_hide("the object 1234567_123456789"));
    CHECK(test, cells_hide("ask key@club.example.test"));
    cells_waiting.item.state = POSTING_COLUMNS_STATE_NEEDS_YES;
    cells_waiting.item.needs = core_str_from_cstr("123456789");
    posting_sheets_kit_write(&cells_pair, &cells_waiting, cells_fill_waiting, cells_fill_claude);
    CHECK(test, posting_sheets_kit_holds(cells_pair.sheet, cells_pair.sheet_bytes, "Ask Claude for these words."));
    CHECK(test, !cells_hide("on 24.12.2026, chat ending 7890, 12345678 bytes"));
}

static void only_our_own_numbers_are_let_through(ctest_t *test) {
    CHECK(test, !cells_hide("the post 0a1234567890123bcdef0123456789ab, by @club"));
    CHECK(test, !cells_hide("0a1234567890123bcdef0123456789ab"));
    CHECK(test, cells_hide("chat1001234567890") && cells_hide("id1001234567890 is gone") && cells_hide("1234567890b is its name"));
    CHECK(test, cells_hide("0a1234567890123bcdef0123456789a") && cells_hide("0a1234567890123bcdef0123456789abc"));
    CHECK(test, cells_hide("0g1234567890123bcdef0123456789ab") && cells_hide("0a1234567890123bcdef0123456789abz"));
}

static void a_phone_number_with_a_plus_is_not_shown(ctest_t *test) {
    CHECK(test, cells_hide("call +000 12 345-67 89") && cells_hide("+00(0)1.234/5678") && cells_hide("(+000 12 345 67 8)"));
    CHECK(test, !cells_hide("at 10:00+02:00 on 24.12.2026") && !cells_hide("+1 of 12 345 67") && !cells_hide("one + 12") && !cells_hide("ends in +"));
}

static void cells_fill_note(rows *builder, const void *subject) {
    posting_sheets_put_note(builder, subject);
}

static void every_told_cell_hides_a_long_number(ctest_t *test) {
    static const char planted[] = "chat -1001234567890 not found";
    const core_str_t told = core_str_from_cstr(planted);
    const posting_columns_note note = {.note_id = core_str_from_cstr("1"), .text = told};
    cells_shown = cells_post(0u);
    cells_shown.item.needs = told;
    cells_shown.item.step = told;
    cells_shown.state_says = told;
    posting_sheets_kit_write(&cells_pair, &cells_shown, cells_fill_post, cells_fill_show);
    CHECK(test, !posting_sheets_kit_holds(cells_pair.sheet, cells_pair.sheet_bytes, "1001234567890"));
    cells_waiting = (posting_columns_waiting){.item = cells_shown.item, .beginning = core_str_from_cstr("First line")};
    posting_sheets_kit_write(&cells_pair, &cells_waiting, cells_fill_waiting, cells_fill_claude);
    CHECK(test, posting_sheets_kit_holds(cells_pair.claude, cells_pair.claude_bytes, planted));
    CHECK(test, !posting_sheets_kit_holds(cells_pair.sheet, cells_pair.sheet_bytes, "1001234567890"));
    posting_sheets_kit_write(&cells_pair, &cells_waiting, cells_fill_not_sent, cells_fill_claude);
    CHECK(test, !posting_sheets_kit_holds(cells_pair.sheet, cells_pair.sheet_bytes, "1001234567890"));
    posting_sheets_kit_write(&cells_pair, &note, cells_fill_note, cells_fill_note);
    CHECK(test, posting_sheets_kit_holds(cells_pair.sheet, cells_pair.sheet_bytes, "Ask Claude for these words."));
    CHECK(test, !posting_sheets_kit_holds(cells_pair.sheet, cells_pair.sheet_bytes, "1001234567890"));
}

static void cells_check_twin(ctest_t *test, rows_fill_fn fill, const posting_sheets_kit_twin *twin) {
    cells_waiting = (posting_columns_waiting){.item = cells_item(), .beginning = core_str_from_cstr("First line")};
    cells_waiting.item.state = POSTING_COLUMNS_STATE_NOT_SENT;
    posting_sheets_kit_write(&cells_pair, &cells_waiting, fill, cells_fill_claude);
    CHECK_EQ_U64(test, posting_sheets_kit_same(test, &cells_pair, twin), 1u);
    cells_waiting.item.has_night = 0u;
    cells_waiting.item.has_post_id = 0u;
    cells_waiting.item.leaves = 0;
    cells_waiting.item.test = 0u;
    posting_sheets_kit_write(&cells_pair, &cells_waiting, fill, cells_fill_claude);
    CHECK_EQ_U64(test, posting_sheets_kit_same(test, &cells_pair, twin), 1u);
    cells_waiting.item.has_item_id = 0u;
    posting_sheets_kit_write(&cells_pair, &cells_waiting, fill, cells_fill_claude);
    CHECK_EQ_U64(test, cells_pair.sheet_bytes, 0u);
}

static void planned_cells_are_as_in_claude(ctest_t *test) {
    cells_check_twin(test, cells_fill_planned, &posting_sheets_kit_planned_twin);
}

static void not_sent_cells_are_as_in_claude(ctest_t *test) {
    cells_check_twin(test, cells_fill_not_sent, &posting_sheets_kit_not_sent_twin);
}

static void no_number_no_row(ctest_t *test) {
    cells_shown = cells_post(0u);
    cells_waiting = (posting_columns_waiting){.item = cells_item(), .beginning = core_str_from_cstr("First line")};
    posting_sheets_kit_write(&cells_pair, &cells_waiting, cells_fill_waiting, cells_fill_claude);
    CHECK_EQ_U64(test, posting_sheets_kit_same(test, &cells_pair, &posting_sheets_kit_list_twin), 1u);
    cells_waiting.item.has_item_id = 0u;
    posting_sheets_kit_write(&cells_pair, &cells_waiting, cells_fill_waiting, cells_fill_claude);
    CHECK_EQ_U64(test, cells_pair.sheet_bytes, 0u);
    cells_shown.item.has_item_id = 0u;
    posting_sheets_kit_write(&cells_pair, &cells_shown, cells_fill_post, cells_fill_show);
    CHECK_EQ_U64(test, cells_pair.sheet_bytes, 0u);
}

static void every_bit_has_its_sentence(ctest_t *test) {
    static const char *const names[CELLS_BITS] = {NULL, "leaves", "title", "day", "starts", "prices",
                                                  "button", "text", "pictures", NULL, NULL, "sentence", "other"};
    core_str_t name;
    for (uint32_t bit = 0u; bit < CELLS_BITS; bit++) {
        const uint32_t unread = 1u << bit;
        posting_sheets_kit_write(&cells_pair, &unread, cells_fill_unread, cells_fill_unread);
        CHECK_EQ_U64(test, posting_sheets_kit_count(&cells_pair, &posting_sheets_post_table, POSTING_SHEETS_SHAPE_UNREAD), names[bit] == NULL ? 0u : 1u);
        if (names[bit] == NULL) continue;
        name = posting_sheets_kit_cell(&cells_pair, POSTING_SHEETS_SHAPE_UNREAD, 0u, "id");
        CHECK_EQ_MEM(test, name.ptr, name.len, names[bit], strlen(names[bit]));
        CHECK(test, posting_sheets_kit_cell(&cells_pair, POSTING_SHEETS_SHAPE_UNREAD, 0u, "text").len > 20u);
    }
}

CTEST_SUITE("posting_sheets_cells",
            {"unread_cells_stay_empty", unread_cells_stay_empty},
            {"too_long_text_is_not_cut", too_long_text_is_not_cut},
            {"planted_words_stay_away", planted_words_stay_away},
            {"long_numbers_and_mail_addresses_are_not_shown", long_numbers_and_mail_addresses_are_not_shown},
            {"only_our_own_numbers_are_let_through", only_our_own_numbers_are_let_through},
            {"a_phone_number_with_a_plus_is_not_shown", a_phone_number_with_a_plus_is_not_shown},
            {"every_told_cell_hides_a_long_number", every_told_cell_hides_a_long_number},
            {"planned_cells_are_as_in_claude", planned_cells_are_as_in_claude},
            {"not_sent_cells_are_as_in_claude", not_sent_cells_are_as_in_claude},
            {"no_number_no_row", no_number_no_row},
            {"every_bit_has_its_sentence", every_bit_has_its_sentence})
