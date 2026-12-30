#include <string.h>

#include "systems/posting/editorial/posting_sheets/src/posting_sheets_internal.h"
#include "systems/posting/editorial/posting_sheets/tests/posting_sheets_kit.h"

enum { CELLS_BITS = 13, CELLS_LONG = POSTING_COLUMNS_TEXT_MAX_BYTES + 1 };

static posting_sheets_kit_pair cells_pair;
static char cells_long[CELLS_LONG];
static posting_page_show_work cells_work;
static uint32_t cells_notes;
static uint32_t cells_places;
static int64_t cells_start_utc;
static posting_columns_show cells_shown;
static posting_columns_waiting cells_waiting;
static const posting_sheets_source cells_source = {.viewer = &posting_sheets_kit_viewer};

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
    static const posting_page_show_input input;
    posting_page_show_room room = {.work = &cells_work, .place_total = cells_places};
    const posting_page_show_source page = {.input = &input, .room = &room};
    static posting_sheets_whole whole;
    whole = (posting_sheets_whole){.page = &page, .work = &cells_work, .plan = {.notes_fit = cells_notes, .places_fit = cells_places},
                                  .source = cells_source};
    whole.source.start_utc = cells_start_utc;
    cells_work.show = *(const posting_columns_show *)subject;
    posting_sheets_put_whole(builder, &whole);
}

static void cells_fill_show(rows *builder, const void *subject) {
    posting_columns_put_show(builder, subject);
}

static void cells_fill_row(rows *builder, const void *subject) {
    const posting_sheets_line line = {.row = subject, .source = &cells_source, .wants_looks = true};
    posting_sheets_put_row(builder, &line);
}

static void cells_fill_claude(rows *builder, const void *subject) {
    posting_columns_put_waiting(builder, subject);
}

static bool cells_is(const char *name, const char *words) {
    const core_str_t cell = posting_sheets_kit_cell(&cells_pair, POSTING_SHEETS_SHAPE_POST, 0u, name);
    return words == NULL ? cell.ptr == NULL : core_str_eq(cell, core_str_from_cstr(words));
}

static void cells_write(void) {
    posting_sheets_kit_write(&cells_pair, &cells_shown, cells_fill_post, cells_fill_show);
}

static void cells_check_post(ctest_t *test, const posting_columns_show *post) {
    posting_sheets_kit_write(&cells_pair, post, cells_fill_post, cells_fill_show);
    CHECK_EQ_U64(test, posting_sheets_kit_same(test, &cells_pair, &posting_sheets_kit_post_twin), 1u);
}

static void unread_cells_stay_empty(ctest_t *test) {
    static const char *const names[CELLS_BITS] = {NULL, "leaves_at", NULL, "night_day", "starts_at", NULL, "button", "text"};
    cells_shown = cells_post(0u);
    cells_check_post(test, &cells_shown);
    for (uint32_t bit = 0u; bit < CELLS_BITS; bit++) {
        cells_shown = cells_post(0u);
        cells_check_post(test, &cells_shown);
        CHECK(test, names[bit] == NULL || !cells_is(names[bit], NULL));
        cells_shown = cells_post(1u << bit);
        cells_check_post(test, &cells_shown);
        CHECK(test, names[bit] == NULL || cells_is(names[bit], NULL));
    }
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
    posting_sheets_kit_write(&cells_pair, &cells_waiting, cells_fill_row, cells_fill_claude);
    CHECK(test, posting_sheets_kit_holds(cells_pair.claude, cells_pair.claude_bytes, "PLANTED"));
    CHECK(test, !posting_sheets_kit_holds(cells_pair.sheet, cells_pair.sheet_bytes, "PLANTED"));
}

static bool cells_hides(uint8_t state, const char *words, const char *unsaid) {
    cells_waiting = (posting_columns_waiting){.item = cells_item()};
    cells_waiting.item.state = state;
    cells_waiting.item.needs = core_str_from_cstr(words);
    posting_sheets_kit_write(&cells_pair, &cells_waiting, cells_fill_row, cells_fill_claude);
    return !posting_sheets_kit_holds(cells_pair.sheet, cells_pair.sheet_bytes, words) && cells_is("said", NULL) && cells_is("unsaid", unsaid);
}

static bool cells_hide(const char *words) {
    return cells_hides(POSTING_COLUMNS_STATE_NOT_SENT, words, "refused");
}

static void long_numbers_and_mail_addresses_are_not_shown(ctest_t *test) {
    CHECK(test, cells_hide("chat -1001234567890 not found"));
    CHECK(test, cells_hide("123456789"));
    CHECK(test, cells_hide("the object 1234567_123456789"));
    CHECK(test, cells_hide("ask key@club.example.test"));
    CHECK(test, cells_hides(POSTING_COLUMNS_STATE_NEEDS_YES, "123456789", "private"));
    CHECK(test, !cells_hide("on 24.12.2026, chat ending 7890, 12345678 bytes"));
}

static void numbers_keys_and_addresses_of_other_shapes_are_not_shown(ctest_t *test) {
    static const char *const hidden[] = {"chat -100 999 888 7776 is gone",
                                         "chat 1009-9988-87776",
                                         "call 0888 123 456",
                                         "chat \uff11\uff12\uff13\uff14\uff15\uff16\uff17\uff18\uff19",
                                         "start_utc 1800300600",
                                         "ask first_last_@example.org",
                                         "ask \u043a\u043b\u0443\u0431@example.org",
                                         "access_token=EAABsbCS1iHgBAexample",
                                         "https://example.org/a?access_token=short",
                                         "abcdefghijklmnopqrstuvwx",
                                         "on 2027-01-16 08:001 234 567",
                                         "chat 2027-91-16 08:00",
                                         "on 2027-01-16 08:00Z12 345",
                                         "chat 1027-01-16 08:00",
                                         "chat -2027-01-16 08:00"};
    for (uint32_t index = 0u; index < sizeof hidden / sizeof hidden[0]; index++) CHECK(test, cells_hide(hidden[index]));
}

static void our_own_dates_and_addresses_are_let_through(ctest_t *test) {
    static const char *const shown[] = {"pub_id=0a1234567890123bcdef0123456789ab waits", "see https://example.org/a-longer-address", "message 42 of 12 345 678",
                                        "abcdefghijklmnopqrstuvw", "it was planned for 2027-01-16 08:00: a rule changed",
                                        "it was planned for 2027-01-16 08:00Z: a rule changed", "at \"2027-12-31 23:59\""};
    for (uint32_t index = 0u; index < sizeof shown / sizeof shown[0]; index++) CHECK(test, !cells_hide(shown[index]));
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

static void cells_note(const char *name, const char *text) {
    cells_work.notes[0] = (posting_columns_note){.note_id = core_str_from_cstr(name), .text = core_str_from_cstr(text)};
    cells_notes = 1u;
    cells_write();
    cells_notes = 0u;
}

static void cells_place(const char *says, uint8_t there) {
    cells_work.places[0] = (posting_columns_place){.has_item_id = there, .channel = core_str_from_cstr("Second place"), .says = core_str_from_cstr(says),
                                                   .state = POSTING_COLUMNS_STATE_NOT_SENT};
    cells_places = 1u;
    cells_write();
    cells_places = 0u;
}

static bool cells_hold_the_number(void) {
    return posting_sheets_kit_holds(cells_pair.sheet, cells_pair.sheet_bytes, "1001234567890");
}

static const char cells_planted[] = "chat -1001234567890 not found";

static bool cells_took_away(uint16_t shape, const char *why) {
    return !cells_hold_the_number() && core_str_eq(posting_sheets_kit_cell(&cells_pair, shape, 0u, "unsaid"), core_str_from_cstr(why));
}

static void every_told_cell_of_a_post_hides_a_long_number(ctest_t *test) {
    const core_str_t told = core_str_from_cstr(cells_planted);
    cells_shown = cells_post(0u);
    cells_shown.item.needs = told;
    cells_shown.item.step = told;
    cells_shown.item.leaves_words = told;
    cells_shown.state_says = told;
    cells_write();
    CHECK(test, posting_sheets_kit_holds(cells_pair.claude, cells_pair.claude_bytes, cells_planted) && !cells_hold_the_number());
    CHECK(test, cells_is("unsaid", "private") && cells_is("says_unsaid", "private") && cells_is("step", "said"));
    CHECK(test, cells_is("step_said", NULL) && cells_is("step_unsaid", "private") && cells_is("leaves_said", NULL));
}

static void every_told_note_and_place_hides_a_long_number(ctest_t *test) {
    cells_shown = cells_post(0u);
    cells_note("1", cells_planted);
    CHECK(test, cells_took_away(POSTING_SHEETS_SHAPE_NOTE, "private"));
    cells_note("not_sent", cells_planted);
    CHECK(test, cells_took_away(POSTING_SHEETS_SHAPE_NOTE, "refused"));
    cells_place(cells_planted, 1u);
    CHECK(test, cells_took_away(POSTING_SHEETS_SHAPE_PLACE, "refused"));
}

static uint32_t cells_told(const char *words, unsigned char *place, size_t bytes) {
    const core_str_t told = core_str_from_cstr(words);
    cells_shown = cells_post(0u);
    cells_shown.item.needs = told;
    cells_shown.item.step = told;
    cells_shown.item.leaves_words = told;
    cells_shown.state_says = told;
    cells_write();
    if (cells_pair.sheet_bytes > bytes) return 0u;
    memcpy(place, cells_pair.sheet, cells_pair.sheet_bytes);
    return cells_pair.sheet_bytes;
}

static void nobody_can_tell_what_was_taken_away(ctest_t *test) {
    static unsigned char first[sizeof cells_pair.sheet];
    static unsigned char second[sizeof cells_pair.sheet];
    const uint32_t bytes = cells_told("chat -1001234567890 not found", first, sizeof first);
    CHECK(test, bytes > 0u && cells_told("somebody rang from 088 123 45 67 89 about it", second, sizeof second) == bytes);
    CHECK(test, memcmp(first, second, bytes) == 0);
}

static bool cells_says(const char *said, const char *shown) {
    cells_shown = cells_post(0u);
    cells_shown.state_says = core_str_from_cstr(said);
    cells_write();
    return cells_is("says", shown);
}

static void one_word_of_the_program_is_not_said(ctest_t *test) {
    CHECK(test, cells_says("It waits.", "It waits.") && cells_says("invented", NULL) && cells_says("invented, too", "Invented, too"));
    CHECK(test, cells_says("zero posts wait", "Zero posts wait") && cells_says("a post waits", "A post waits") && cells_says("{odd} words", "{odd} words"));
}

static bool cells_note_stands(const char *name, const char *text, const char *needs) {
    cells_shown = cells_post(0u);
    cells_shown.item.state = POSTING_COLUMNS_STATE_NOT_SENT;
    cells_shown.item.needs = core_str_from_cstr(needs);
    cells_note(name, text);
    return posting_sheets_kit_count(&cells_pair, POSTING_SHEETS_SHAPE_NOTE) == 1u;
}

static void a_note_that_says_the_reason_again_stays_away(ctest_t *test) {
    CHECK(test, !cells_note_stands("not_sent", "not sent: nobody was there", "nobody was there"));
    CHECK(test, !cells_note_stands("not_sent", "nobody was there", "nobody was there"));
    CHECK(test, !cells_note_stands("not_sent", "not sent: chat 1234567890 not found", "chat 1234567890 not found"));
    CHECK(test, cells_note_stands("not_sent", "not sent: nobody was there, and more", "nobody was there"));
    CHECK(test, cells_note_stands("not_sent", "not sent", "sent") && cells_note_stands("invented", "nobody was there", "nobody was there"));
    CHECK(test, !cells_note_stands("content_hash", "content_hash: none", "nobody was there"));
}

static void a_reason_that_only_a_note_knows_becomes_the_reason(ctest_t *test) {
    CHECK(test, !cells_note_stands("not_sent", "not sent: nobody was there", ""));
    CHECK(test, cells_is("said", "Nobody was there"));
}

static void what_nobody_wrote_is_no_fact(ctest_t *test) {
    cells_shown = cells_post(0u);
    CHECK(test, cells_shown.item.test == 1u);
    cells_write();
    CHECK(test, cells_is("button", "Tickets") && cells_is("test", "1") && cells_is("ends_at", "1800007200"));
    cells_shown.button = core_str_from_cstr("none");
    cells_shown.item.test = 0u;
    cells_shown.ends = 0;
    cells_shown.item.leaves_words = core_str_from_cstr("none");
    cells_write();
    CHECK(test, cells_is("button", NULL) && cells_is("test", "0") && cells_is("ends_at", NULL) && cells_is("leaves", NULL));
    CHECK(test, cells_is("leaves_said", NULL));
}

static bool cells_place_says(const char *says, const char *shown) {
    cells_shown = cells_post(0u);
    cells_place(says, 1u);
    if (posting_sheets_kit_count(&cells_pair, POSTING_SHEETS_SHAPE_PLACE) != 1u) return false;
    return core_str_eq(posting_sheets_kit_cell(&cells_pair, POSTING_SHEETS_SHAPE_PLACE, 0u, "says"), core_str_from_cstr(shown));
}

static void a_place_says_what_the_post_does_not(ctest_t *test) {
    CHECK(test, cells_place_says("It waits.", "") && cells_place_says("failed", ""));
    CHECK(test, cells_place_says("Too long for this place.", "Too long for this place."));
    cells_place("Too long for this place.", 0u);
    CHECK_EQ_U64(test, posting_sheets_kit_count(&cells_pair, POSTING_SHEETS_SHAPE_PLACE), 0u);
}

static bool cells_goes_out(uint8_t state, const char *words, const char *leaves, const char *said) {
    cells_shown = cells_post(0u);
    cells_shown.item.state = state;
    cells_shown.item.leaves = 1800000000;
    cells_shown.item.leaves_words = core_str_from_cstr(words);
    cells_write();
    return cells_is("leaves", leaves) && cells_is("leaves_said", said) && cells_is("leaves_at", "1800000000");
}

static void a_time_is_no_machine_word(ctest_t *test) {
    static const uint8_t past[] = {POSTING_COLUMNS_STATE_NOT_SENT, POSTING_COLUMNS_STATE_TOO_LATE, POSTING_COLUMNS_STATE_HAS_BEGUN,
                                   POSTING_COLUMNS_STATE_TAKEN_BACK, POSTING_COLUMNS_STATE_POSTED, POSTING_COLUMNS_STATE_GONE,
                                   POSTING_COLUMNS_STATE_STILL_ONLINE};
    for (uint8_t state = POSTING_COLUMNS_STATE_NONE; state <= POSTING_COLUMNS_STATE_COUNT; state++) {
        const bool is_over = memchr(past, state, sizeof past) != NULL;
        const bool is_settled = is_over || state == POSTING_COLUMNS_STATE_PLANNED || state == POSTING_COLUMNS_STATE_WAITS_OTHERS;
        const char *leaves = is_over ? "was" : "planned";
        if (state == POSTING_COLUMNS_STATE_WAITS_OTHERS) leaves = "latest";
        CHECK(test, cells_goes_out(state, "Friday at 10:00", leaves, is_settled ? NULL : "Friday at 10:00"));
        CHECK(test, cells_goes_out(state, "due_utc 1800000000, when it is approved", leaves, NULL));
    }
}

static bool cells_dated(int64_t start_utc, const char *moment) {
    cells_start_utc = start_utc;
    cells_note("date", "date: Friday");
    cells_start_utc = 0;
    return cells_is("event_at", moment) && posting_sheets_kit_count(&cells_pair, POSTING_SHEETS_SHAPE_NOTE) == (moment == NULL ? 1u : 0u);
}

static void a_post_without_event_has_its_date(ctest_t *test) {
    cells_shown = cells_post(0u);
    cells_shown.starts = 0;
    CHECK(test, cells_dated(1800000000, "1800000000") && cells_dated(0, NULL));
    cells_shown.unread = POSTING_COLUMNS_UNREAD_STARTS;
    CHECK(test, cells_dated(1800000000, NULL));
    cells_shown.unread = 0u;
    cells_shown.starts = 1800000000;
    CHECK(test, cells_dated(1800000000, NULL));
}

static bool cells_asks_in(uint8_t state, const char *leaves, const char *needs, const char *step) {
    cells_shown = cells_post(0u);
    cells_shown.item.state = state;
    cells_shown.item.leaves_words = core_str_from_cstr(leaves);
    cells_shown.item.needs = core_str_from_cstr(needs);
    cells_shown.item.step = core_str_from_cstr(step);
    cells_write();
    return cells_is("step", "ask");
}

static void a_post_without_reason_and_step_sends_to_claude(ctest_t *test) {
    static const uint8_t settled[] = {POSTING_COLUMNS_STATE_POSTED, POSTING_COLUMNS_STATE_SENDING, POSTING_COLUMNS_STATE_TAKEN_BACK,
                                      POSTING_COLUMNS_STATE_NOT_SURE, POSTING_COLUMNS_STATE_STILL_ONLINE};
    for (uint8_t state = POSTING_COLUMNS_STATE_NONE; state <= POSTING_COLUMNS_STATE_COUNT; state++) {
        CHECK_EQ_U64(test, cells_asks_in(state, "", "", ""), memchr(settled, state, sizeof settled) == NULL ? 1u : 0u);
        CHECK(test, !cells_asks_in(state, "", "a picture", "") && !cells_asks_in(state, "", "", "approve it"));
    }
    CHECK(test, !cells_asks_in(POSTING_COLUMNS_STATE_PLANNED, "by itself", "", ""));
    CHECK(test, cells_asks_in(POSTING_COLUMNS_STATE_NEEDS_YES, "by itself", "", ""));
}

static void a_row_without_reason_and_step_sends_to_claude(ctest_t *test) {
    cells_waiting = (posting_columns_waiting){.item = cells_item()};
    cells_waiting.item.needs = (core_str_t){0};
    cells_waiting.item.step = (core_str_t){0};
    posting_sheets_kit_write(&cells_pair, &cells_waiting, cells_fill_row, cells_fill_claude);
    CHECK(test, cells_is("unsaid", "ask"));
    cells_waiting.item.step = core_str_from_cstr("approve it");
    posting_sheets_kit_write(&cells_pair, &cells_waiting, cells_fill_row, cells_fill_claude);
    CHECK(test, cells_is("unsaid", NULL) && cells_is("said", NULL));
}

static void a_row_has_the_cells_of_claude(ctest_t *test) {
    cells_waiting = (posting_columns_waiting){.item = cells_item()};
    posting_sheets_kit_write(&cells_pair, &cells_waiting, cells_fill_row, cells_fill_claude);
    CHECK_EQ_U64(test, posting_sheets_kit_same(test, &cells_pair, &posting_sheets_kit_list_twin), 1u);
    cells_waiting.item.has_night = 0u;
    cells_waiting.item.has_post_id = 0u;
    cells_waiting.item.leaves = 0;
    cells_waiting.item.test = 0u;
    posting_sheets_kit_write(&cells_pair, &cells_waiting, cells_fill_row, cells_fill_claude);
    CHECK_EQ_U64(test, posting_sheets_kit_same(test, &cells_pair, &posting_sheets_kit_list_twin), 1u);
}

static void no_number_no_row(ctest_t *test) {
    cells_waiting = (posting_columns_waiting){.item = cells_item()};
    cells_waiting.item.has_item_id = 0u;
    posting_sheets_kit_write(&cells_pair, &cells_waiting, cells_fill_row, cells_fill_claude);
    CHECK_EQ_U64(test, cells_pair.sheet_bytes, 0u);
    cells_shown = cells_post(0u);
    cells_shown.item.has_item_id = 0u;
    cells_write();
    CHECK_EQ_U64(test, cells_pair.sheet_bytes, 0u);
}

static void every_bit_has_its_word(ctest_t *test) {
    static const char *const names[CELLS_BITS] = {NULL, "leaves", "title", "day", "starts", "prices",
                                                  "button", "text", "pictures", NULL, NULL, "sentence", "other"};
    for (uint32_t bit = 0u; bit < CELLS_BITS; bit++) {
        cells_shown = cells_post(1u << bit);
        cells_write();
        CHECK_EQ_U64(test, posting_sheets_kit_count(&cells_pair, POSTING_SHEETS_SHAPE_UNREAD), names[bit] == NULL ? 0u : 1u);
        if (names[bit] == NULL) continue;
        CHECK(test, core_str_eq(posting_sheets_kit_cell(&cells_pair, POSTING_SHEETS_SHAPE_UNREAD, 0u, "id"), core_str_from_cstr(names[bit])));
        CHECK(test, core_str_eq(posting_sheets_kit_cell(&cells_pair, POSTING_SHEETS_SHAPE_UNREAD, 0u, "what"), core_str_from_cstr(names[bit])));
    }
}

CTEST_SUITE("posting_sheets_cells",
            {"unread_cells_stay_empty", unread_cells_stay_empty},
            {"too_long_text_is_not_cut", too_long_text_is_not_cut},
            {"planted_words_stay_away", planted_words_stay_away},
            {"long_numbers_and_mail_addresses_are_not_shown", long_numbers_and_mail_addresses_are_not_shown},
            {"numbers_keys_and_addresses_of_other_shapes_are_not_shown", numbers_keys_and_addresses_of_other_shapes_are_not_shown},
            {"our_own_dates_and_addresses_are_let_through", our_own_dates_and_addresses_are_let_through},
            {"only_our_own_numbers_are_let_through", only_our_own_numbers_are_let_through},
            {"a_phone_number_with_a_plus_is_not_shown", a_phone_number_with_a_plus_is_not_shown},
            {"every_told_cell_of_a_post_hides_a_long_number", every_told_cell_of_a_post_hides_a_long_number},
            {"nobody_can_tell_what_was_taken_away", nobody_can_tell_what_was_taken_away},
            {"every_told_note_and_place_hides_a_long_number", every_told_note_and_place_hides_a_long_number},
            {"one_word_of_the_program_is_not_said", one_word_of_the_program_is_not_said},
            {"a_note_that_says_the_reason_again_stays_away", a_note_that_says_the_reason_again_stays_away},
            {"a_reason_that_only_a_note_knows_becomes_the_reason", a_reason_that_only_a_note_knows_becomes_the_reason},
            {"what_nobody_wrote_is_no_fact", what_nobody_wrote_is_no_fact},
            {"a_place_says_what_the_post_does_not", a_place_says_what_the_post_does_not},
            {"a_time_is_no_machine_word", a_time_is_no_machine_word},
            {"a_post_without_event_has_its_date", a_post_without_event_has_its_date},
            {"a_post_without_reason_and_step_sends_to_claude", a_post_without_reason_and_step_sends_to_claude},
            {"a_row_without_reason_and_step_sends_to_claude", a_row_without_reason_and_step_sends_to_claude},
            {"a_row_has_the_cells_of_claude", a_row_has_the_cells_of_claude},
            {"no_number_no_row", no_number_no_row},
            {"every_bit_has_its_word", every_bit_has_its_word})
