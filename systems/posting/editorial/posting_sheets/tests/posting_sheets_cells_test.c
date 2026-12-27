#include <string.h>

#include "systems/posting/editorial/posting_sheets/src/posting_sheets_internal.h"
#include "systems/posting/editorial/posting_sheets/tests/posting_sheets_kit.h"

enum { CELLS_BITS = 13, CELLS_LONG = POSTING_COLUMNS_TEXT_MAX_BYTES + 1 };

static posting_sheets_kit_pair cells_pair;
static char cells_long[CELLS_LONG];
static posting_columns_show cells_shown;
static bool cells_dated;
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
    posting_sheets_put_post(builder, subject);
}

static void cells_fill_show(rows *builder, const void *subject) {
    posting_columns_put_show(builder, subject);
}

static void cells_fill_waiting(rows *builder, const void *subject) {
    posting_sheets_put_waiting(builder, subject);
    posting_sheets_say_row(builder, POSTING_SHEETS_SHAPE_WAITING, subject, &cells_source);
}

static void cells_fill_planned(rows *builder, const void *subject) {
    posting_sheets_put_planned(builder, subject);
    posting_sheets_say_row(builder, POSTING_SHEETS_SHAPE_PLANNED, subject, &cells_source);
}

static void cells_fill_not_sent(rows *builder, const void *subject) {
    posting_sheets_put_not_sent(builder, subject);
    posting_sheets_say_row(builder, POSTING_SHEETS_SHAPE_NOT_SENT, subject, &cells_source);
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

static bool cells_says(const char *said, const char *shown) {
    cells_shown = cells_post(0u);
    cells_shown.state_says = core_str_from_cstr(said);
    posting_sheets_kit_write(&cells_pair, &cells_shown, cells_fill_post, cells_fill_show);
    return posting_sheets_kit_holds(cells_pair.sheet, cells_pair.sheet_bytes, shown);
}

static void one_word_of_the_program_is_not_said(ctest_t *test) {
    CHECK(test, cells_says("It waits.", "It waits.") && !cells_says("invented", "invented") && cells_says("invented, too", "Invented, too"));
    CHECK(test, cells_says("zero posts wait", "Zero posts wait") && cells_says("a post waits", "A post waits") && cells_says("{odd} words", "{odd} words"));
}

static void a_refusal_in_a_note_names_the_channel(ctest_t *test) {
    const posting_columns_note note = {.note_id = core_str_from_cstr("not_sent"), .text = core_str_from_cstr("chat -1001234567890 not found")};
    posting_sheets_kit_write(&cells_pair, &note, cells_fill_note, cells_fill_note);
    CHECK(test, posting_sheets_kit_holds(cells_pair.sheet, cells_pair.sheet_bytes, "Refused by the channel."));
    CHECK(test, !posting_sheets_kit_holds(cells_pair.sheet, cells_pair.sheet_bytes, "1001234567890"));
}

static bool cells_said_above(const char *name, const char *text, const char *needs) {
    const posting_columns_note note = {.note_id = core_str_from_cstr(name), .text = core_str_from_cstr(text)};
    cells_shown = cells_post(0u);
    cells_shown.item.state = POSTING_COLUMNS_STATE_NOT_SENT;
    cells_shown.item.needs = core_str_from_cstr(needs);
    return posting_sheets_is_said_above(&note, &cells_shown, false);
}

static void a_note_that_says_the_reason_again_stays_away(ctest_t *test) {
    CHECK(test, cells_said_above("not_sent", "not sent: nobody was there", "nobody was there"));
    CHECK(test, cells_said_above("not_sent", "nobody was there", "nobody was there"));
    CHECK(test, cells_said_above("not_sent", "not sent: chat 1234567890 not found", "chat 1234567890 not found"));
    CHECK(test, !cells_said_above("not_sent", "not sent: nobody was there, and more", "nobody was there"));
    CHECK(test, !cells_said_above("not_sent", "not sent: nobody was there", "") && !cells_said_above("not_sent", "not sent", "sent"));
    CHECK(test, !cells_said_above("invented", "nobody was there", "nobody was there"));
}

static void cells_fill_facts(rows *builder, const void *subject) {
    posting_sheets_put_post(builder, subject);
    posting_sheets_put_facts(builder, subject, &cells_source);
    posting_sheets_put_step(builder, &cells_shown.item, &cells_source);
}

static void cells_facts(ctest_t *test, uint32_t unread, uint32_t facts, uint32_t times) {
    cells_shown.unread = (uint8_t)(unread & UINT8_MAX);
    posting_sheets_kit_write(&cells_pair, &cells_shown, cells_fill_facts, cells_fill_show);
    CHECK_EQ_U64(test, posting_sheets_kit_count(&cells_pair, &posting_sheets_post_table, POSTING_SHEETS_SHAPE_FACT), facts);
    CHECK_EQ_U64(test, posting_sheets_kit_count(&cells_pair, &posting_sheets_post_table, POSTING_SHEETS_SHAPE_TIME), times);
}

static uint32_t cells_said(const char *const *words, uint32_t count) {
    uint32_t said = 0u;
    for (uint32_t index = 0u; index < count; index++) said += posting_sheets_kit_holds(cells_pair.sheet, cells_pair.sheet_bytes, words[index]) ? 1u : 0u;
    return said;
}

static void cells_fill_every_fact(void) {
    cells_shown = cells_post(0u);
    cells_shown.state_says = core_str_from_cstr("the state in words");
    cells_shown.item.leaves_words = core_str_from_cstr("by itself");
    cells_shown.item.needs = core_str_from_cstr("a picture");
    cells_shown.item.step = core_str_from_cstr("chat 1234567890");
    cells_shown.item.test = 1u;
    cells_shown.prices = core_str_from_cstr("10 to 20");
    cells_shown.button = core_str_from_cstr("Tickets");
    cells_shown.starts = 1800000000;
    cells_shown.ends = 1800003600;
}

static void a_fact_has_its_label_and_none_stands_alone(ctest_t *test) {
    static const char *const labels[] = {"Planned for", "What is missing", "Next step, through Claude", "Prices", "Button", "test channel", "Begins", "Ends",
                                         "In detail", "A picture", "by itself", "The state"};
    static const char *const never[] = {"1234567890", "Why it was not sent", "By itself", "a picture", "the state in"};
    static const char *const closed[] = {"by itself", "Planned for", "Tickets", "Button", "Begins", "Ends"};
    cells_fill_every_fact();
    cells_facts(test, 0u, 7u, 2u);
    CHECK_EQ_U64(test, cells_said(labels, 12u), 12u);
    CHECK_EQ_U64(test, cells_said(never, 5u), 0u);
    cells_facts(test, POSTING_COLUMNS_UNREAD_LEAVES | POSTING_COLUMNS_UNREAD_BUTTON | POSTING_COLUMNS_UNREAD_STARTS, 5u, 0u);
    CHECK_EQ_U64(test, cells_said(closed, 6u), 0u);
}

static void cells_fill_place(rows *builder, const void *subject) {
    posting_sheets_put_post(builder, &cells_shown);
    for (uint32_t index = 0u; index < 2u; index++) posting_sheets_put_place_fact(builder, subject, core_str_from_cstr("It is held."), index);
}

static uint64_t cells_places(const char *says, uint8_t there) {
    const posting_columns_place place = {.has_item_id = there, .channel = core_str_from_cstr("Second place"), .says = core_str_from_cstr(says),
                                         .state = POSTING_COLUMNS_STATE_NOT_SENT};
    cells_shown = cells_post(0u);
    posting_sheets_kit_write(&cells_pair, &place, cells_fill_place, cells_fill_place);
    return posting_sheets_kit_count(&cells_pair, &posting_sheets_post_table, POSTING_SHEETS_SHAPE_FACT);
}

static void a_place_says_what_the_post_does_not(ctest_t *test) {
    static const char *const said[] = {"Second place", "Too long for this place.", "place_00", "place_01"};
    CHECK_EQ_U64(test, cells_places("It is held.", 1u) + cells_places("failed", 1u) + cells_places("Too long for this place.", 0u), 0u);
    CHECK_EQ_U64(test, cells_places("Too long for this place.", 1u), 2u);
    CHECK_EQ_U64(test, cells_said(said, 4u), 4u);
    CHECK(test, cells_places("chat -1001234567890 not found", 1u) == 2u && cells_said(said, 1u) == 1u);
    CHECK(test, !posting_sheets_kit_holds(cells_pair.sheet, cells_pair.sheet_bytes, "1001234567890"));
}

static bool cells_goes_out(uint8_t state, const char *words, const char *label) {
    cells_shown = cells_post(0u);
    cells_shown.item.state = state;
    cells_shown.item.leaves = 1800000000;
    cells_shown.item.leaves_words = core_str_from_cstr(words);
    cells_shown.starts = 0;
    cells_shown.ends = 0;
    posting_sheets_kit_write(&cells_pair, &cells_shown, cells_fill_facts, cells_fill_facts);
    return posting_sheets_kit_holds(cells_pair.sheet, cells_pair.sheet_bytes, label);
}

static void a_time_is_no_machine_word(ctest_t *test) {
    static const uint8_t past[] = {POSTING_COLUMNS_STATE_NOT_SENT, POSTING_COLUMNS_STATE_TOO_LATE, POSTING_COLUMNS_STATE_HAS_BEGUN,
                                   POSTING_COLUMNS_STATE_TAKEN_BACK, POSTING_COLUMNS_STATE_POSTED, POSTING_COLUMNS_STATE_GONE,
                                   POSTING_COLUMNS_STATE_STILL_ONLINE};
    for (uint8_t state = POSTING_COLUMNS_STATE_NONE; state <= POSTING_COLUMNS_STATE_COUNT; state++) {
        const bool is_over = memchr(past, state, sizeof past) != NULL;
        const bool is_settled = is_over || state == POSTING_COLUMNS_STATE_PLANNED || state == POSTING_COLUMNS_STATE_WAITS_OTHERS;
        const char *label = is_over ? "Was to go out" : "Planned for";
        if (state == POSTING_COLUMNS_STATE_WAITS_OTHERS) label = "At the latest";
        CHECK(test, cells_goes_out(state, "Friday at 10:00", label));
        CHECK_EQ_U64(test, posting_sheets_kit_count(&cells_pair, &posting_sheets_post_table, POSTING_SHEETS_SHAPE_TIME), is_settled ? 1u : 0u);
        CHECK(test, cells_goes_out(state, "due_utc 1800000000, when it is approved", label));
        CHECK_EQ_U64(test, posting_sheets_kit_count(&cells_pair, &posting_sheets_post_table, POSTING_SHEETS_SHAPE_TIME), 1u);
    }
}

static void cells_fill_date(rows *builder, const void *subject) {
    const int64_t *start_utc = subject;
    posting_sheets_put_post(builder, &cells_shown);
    cells_dated = posting_sheets_put_date(builder, &cells_shown, *start_utc);
}

static uint64_t cells_dates(int64_t start_utc) {
    posting_sheets_kit_write(&cells_pair, &start_utc, cells_fill_date, cells_fill_date);
    return posting_sheets_kit_count(&cells_pair, &posting_sheets_post_table, POSTING_SHEETS_SHAPE_TIME);
}

static void a_post_without_event_has_its_date(ctest_t *test) {
    cells_shown = cells_post(0u);
    cells_shown.starts = 0;
    CHECK(test, cells_dates(1800000000) == 1u && cells_dated && posting_sheets_kit_holds(cells_pair.sheet, cells_pair.sheet_bytes, "Date"));
    CHECK(test, cells_dates(0) == 0u && !cells_dated);
    cells_shown.unread = POSTING_COLUMNS_UNREAD_STARTS;
    CHECK(test, cells_dates(1800000000) == 0u && !cells_dated);
    cells_shown.unread = 0u;
    cells_shown.starts = 1800000000;
    CHECK(test, cells_dates(1800000000) == 0u && !cells_dated);
}

static void a_fact_without_words_is_left_out(ctest_t *test) {
    static const char *const labels[] = {"Why it was not sent", "What is missing", "Next step, through Claude", "Prices", "test channel", "Ends"};
    cells_fill_every_fact();
    cells_shown.item.state = POSTING_COLUMNS_STATE_NOT_SENT;
    cells_shown.item.step = (core_str_t){0};
    cells_shown.item.test = 0u;
    cells_shown.prices = core_str_from_cstr("none");
    cells_shown.ends = 0;
    cells_facts(test, 0u, 3u, 2u);
    CHECK_EQ_U64(test, cells_said(labels, 6u), 1u);
    CHECK_EQ_U64(test, cells_said(labels, 1u), 1u);
    cells_shown.item.has_item_id = 0u;
    posting_sheets_kit_write(&cells_pair, &cells_shown, cells_fill_facts, cells_fill_show);
    CHECK_EQ_U64(test, cells_pair.sheet_bytes, 0u);
}

static bool cells_ask(rows_fill_fn fill, const void *subject) {
    posting_sheets_kit_write(&cells_pair, subject, fill, fill);
    return posting_sheets_kit_holds(cells_pair.sheet, cells_pair.sheet_bytes, "Ask Claude what to do with this post.");
}

static bool cells_asks_in(uint8_t state, const char *leaves, const char *needs, const char *step) {
    cells_shown = cells_post(0u);
    cells_shown.item.state = state;
    cells_shown.item.leaves_words = core_str_from_cstr(leaves);
    cells_shown.item.needs = core_str_from_cstr(needs);
    cells_shown.item.step = core_str_from_cstr(step);
    return cells_ask(cells_fill_facts, &cells_shown);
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
    CHECK(test, cells_asks_in(POSTING_COLUMNS_STATE_NEEDS_YES, "", "", ""));
    cells_waiting = (posting_columns_waiting){.item = cells_shown.item};
    CHECK(test, cells_ask(cells_fill_waiting, &cells_waiting) && cells_ask(cells_fill_not_sent, &cells_waiting));
    cells_waiting.item.step = core_str_from_cstr("approve it");
    CHECK(test, !cells_ask(cells_fill_waiting, &cells_waiting) && !cells_ask(cells_fill_not_sent, &cells_waiting));
}

static void cells_fill_post_note(rows *builder, const void *subject) {
    posting_sheets_put_post(builder, &cells_shown);
    posting_sheets_put_note(builder, subject);
}

static void the_note_of_the_hash_stays_away(ctest_t *test) {
    const posting_columns_note hash = {.note_id = core_str_from_cstr("content_hash"), .text = core_str_from_cstr("content_hash: none")};
    const posting_columns_note other = {.note_id = core_str_from_cstr("content"), .text = core_str_from_cstr("content: old")};
    cells_shown = cells_post(0u);
    posting_sheets_kit_write(&cells_pair, &hash, cells_fill_post_note, cells_fill_post_note);
    CHECK_EQ_U64(test, posting_sheets_kit_count(&cells_pair, &posting_sheets_post_table, POSTING_SHEETS_SHAPE_NOTE), 0u);
    posting_sheets_kit_write(&cells_pair, &other, cells_fill_post_note, cells_fill_post_note);
    CHECK_EQ_U64(test, posting_sheets_kit_count(&cells_pair, &posting_sheets_post_table, POSTING_SHEETS_SHAPE_NOTE), 1u);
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
            {"a_fact_has_its_label_and_none_stands_alone", a_fact_has_its_label_and_none_stands_alone},
            {"one_word_of_the_program_is_not_said", one_word_of_the_program_is_not_said},
            {"a_refusal_in_a_note_names_the_channel", a_refusal_in_a_note_names_the_channel},
            {"a_note_that_says_the_reason_again_stays_away", a_note_that_says_the_reason_again_stays_away},
            {"numbers_keys_and_addresses_of_other_shapes_are_not_shown", numbers_keys_and_addresses_of_other_shapes_are_not_shown},
            {"our_own_dates_and_addresses_are_let_through", our_own_dates_and_addresses_are_let_through},
            {"a_place_says_what_the_post_does_not", a_place_says_what_the_post_does_not},
            {"a_time_is_no_machine_word", a_time_is_no_machine_word},
            {"a_post_without_event_has_its_date", a_post_without_event_has_its_date},
            {"a_fact_without_words_is_left_out", a_fact_without_words_is_left_out},
            {"a_post_without_reason_and_step_sends_to_claude", a_post_without_reason_and_step_sends_to_claude},
            {"a_row_without_reason_and_step_sends_to_claude", a_row_without_reason_and_step_sends_to_claude},
            {"the_note_of_the_hash_stays_away", the_note_of_the_hash_stays_away},
            {"planned_cells_are_as_in_claude", planned_cells_are_as_in_claude},
            {"not_sent_cells_are_as_in_claude", not_sent_cells_are_as_in_claude},
            {"no_number_no_row", no_number_no_row},
            {"every_bit_has_its_sentence", every_bit_has_its_sentence})
