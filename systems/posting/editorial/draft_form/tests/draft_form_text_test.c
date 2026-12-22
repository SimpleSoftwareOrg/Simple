#include <string.h>

#include "lib/fmt/post/post.h"
#include "systems/posting/editorial/draft_form/tests/draft_form_check.h"

enum {
    TEXT_TITLE = 1,
    TEXT_DATE = 2,
    TEXT_SHORT = 4,
    TEXT_FULL = 8,
    TEXT_LINEUP = 16,
    TEXT_DRESS = 32,
    TEXT_PRICES = 64,
    TEXT_ALL = 127,
    TEXT_NO_PRICES = 63
};

typedef struct text_part_row {
    uint8_t part;
    const char *english;
    const char *bulgarian;
} text_part_row;

static const text_part_row text_parts[] = {
    {0, "", ""},
    {TEXT_TITLE, "Lantern Night", "Lantern Night"},
    {TEXT_DATE, "8.11 | 18:00", "8.11 | 18:00"},
    {TEXT_SHORT, "A quiet evening.", "Тиха вечер."},
    {TEXT_FULL, "Paper lamps in every room.", "Хартиени лампи във всяка стая."},
    {TEXT_LINEUP, "Lineup: DJ Nova, DJ Kestrel", "Артисти: DJ Nova, DJ Kestrel"},
    {TEXT_DRESS, "Dress code: Warm colours.", "Дрескод: Топли цветове."},
    {TEXT_PRICES, "Tickets: Early bird: 15.00 EUR / person; Pair: 25.05 EUR / couple; Guest list: Free",
     "Билети: Ранен билет: 15.00 EUR / човек; Двойка: 25.05 EUR / двойка; Списък: Безплатно"}
};

static const char text_weekly[] =
    "8.11 | 18:00\n\nТиха вечер.\n\nДрескод: Топли цветове."
    "\n\n---\n\n"
    "8.11 | 18:00\n\nA quiet evening.\n\nDress code: Warm colours.";

static void test_each_part_alone(ctest_t *test) {
    for (size_t index = 0; index < sizeof text_parts / sizeof text_parts[0]; index++) {
        draft_form_kit_open(text_parts[index].part);
        draft_form_kit_text_is(test, text_parts[index].english);
        draft_form_kit_two_languages("bg", "\0\0");
        draft_form_kit_text_is(test, text_parts[index].bulgarian);
    }
}

static void test_all_parts_in_english_with_a_short_date(ctest_t *test) {
    draft_form_kit_open(TEXT_ALL);
    draft_form_kit_text_is(test,
                           "8.11 | 18:00\nLantern Night\n\nA quiet evening.\n\nPaper lamps in every room.\n\n"
                           "Lineup: DJ Nova, DJ Kestrel\n\nDress code: Warm colours.\n\n"
                           "Tickets: Early bird: 15.00 EUR / person; Pair: 25.05 EUR / couple; Guest list: Free");
}

static void test_all_parts_in_bulgarian_with_a_long_date(ctest_t *test) {
    draft_form_kit_open(TEXT_ALL);
    draft_form_kit_two_languages("bg", "\0\0");
    draft_form_kit_now.form.date_style = 1u;
    draft_form_kit_text_is(test,
                           "Lantern Night\nНед, 08 ное 2026, 18:00\n\nТиха вечер.\n\nХартиени лампи във всяка стая.\n\n"
                           "Артисти: DJ Nova, DJ Kestrel\n\nДрескод: Топли цветове.\n\n"
                           "Билети: Ранен билет: 15.00 EUR / човек; "
                           "Двойка: 25.05 EUR / двойка; Списък: Безплатно");
}

static void test_two_languages_read_like_the_weekly_post(ctest_t *test) {
    draft_form_kit_open(TEXT_DATE | TEXT_SHORT | TEXT_DRESS);
    draft_form_kit_two_languages("bg", "en");
    draft_form_kit_text_is(test, text_weekly);
}

static void test_a_second_language_without_texts_keeps_date_and_title(ctest_t *test) {
    draft_form_kit_open(TEXT_TITLE | TEXT_DATE | TEXT_SHORT);
    draft_form_kit_two_languages("bg", "en");
    draft_form_kit_now.event.short_description_en.len = 0;
    draft_form_kit_text_is(test, "8.11 | 18:00\nLantern Night\n\nТиха вечер.\n\n---\n\n8.11 | 18:00\nLantern Night");
}

static void test_the_same_language_twice_is_one_block(ctest_t *test) {
    draft_form_kit_open(TEXT_SHORT);
    draft_form_kit_two_languages("en", "en");
    draft_form_kit_text_is(test, "A quiet evening.");
    draft_form_kit_two_languages("en", "de");
    draft_form_kit_text_is(test, "A quiet evening.");
}

static void test_a_line_stands_only_between_two_texts(ctest_t *test) {
    draft_form_kit_open(TEXT_SHORT);
    draft_form_kit_two_languages("bg", "en");
    draft_form_kit_now.event.short_description_en.len = 0;
    draft_form_kit_text_is(test, "Тиха вечер.");
    draft_form_kit_two_languages("en", "bg");
    draft_form_kit_text_is(test, "Тиха вечер.");
}

static void test_a_link_stands_last_in_each_language(ctest_t *test) {
    draft_form_kit_open(TEXT_SHORT);
    draft_form_kit_two_languages("en", "bg");
    draft_form_kit_now.request.link = core_str_from_cstr("https://club.example/events/lantern-night");
    draft_form_kit_text_is(test,
                           "A quiet evening.\n\nDetails: https://club.example/events/lantern-night\n\n---\n\n"
                           "Тиха вечер.\n\nПодробности: https://club.example/events/lantern-night");
    draft_form_kit_now.form.parts = 0;
    draft_form_kit_text_is(test, "");
}

static void test_a_bad_link_makes_no_draft(ctest_t *test) {
    static const char *const links[] = {"http://club.example/", "https://club.example/a b", "https://club.example/\n", "club"};
    for (size_t index = 0; index < sizeof links / sizeof links[0]; index++) {
        draft_form_kit_open(TEXT_ALL);
        draft_form_kit_now.request.link = core_str_from_cstr(links[index]);
        CHECK_EQ_I64(test, draft_form_kit_build(), DRAFT_FORM_BAD_REQUEST);
        CHECK_EQ_U64(test, draft_form_kit_now.draft.text_bytes, 0u);
    }
}

static void test_missing_facts_leave_no_empty_label(ctest_t *test) {
    draft_form_kit_open(TEXT_ALL);
    draft_form_kit_now.event.has_tickets = 0;
    draft_form_kit_now.event.djs = draft_form_kit_slice("\n\n", CALENDAR_DJS_MAX);
    draft_form_kit_now.event.dress_code = draft_form_kit_slice("  ", CALENDAR_DRESS_CODE_MAX);
    draft_form_kit_now.event.description_en.len = 0;
    draft_form_kit_text_is(test, "8.11 | 18:00\nLantern Night\n\nA quiet evening.");
    draft_form_kit_now.event.has_content = 0;
    draft_form_kit_text_is(test, "8.11 | 18:00\nLantern Night");
}

static void test_prices_off_means_no_ticket_text(ctest_t *test) {
    draft_form_kit_open(TEXT_NO_PRICES);
    CHECK_EQ_I64(test, draft_form_kit_build(), DRAFT_FORM_READY);
    core_str_t text = {draft_form_kit_now.room.text, draft_form_kit_now.draft.text_bytes};
    CHECK(test, core_str_find(text, core_str_from_cstr("Early")) == CORE_NPOS);
    CHECK(test, core_str_find(text, core_str_from_cstr("EUR")) == CORE_NPOS);
    CHECK(test, core_str_find(text, core_str_from_cstr("Tickets")) == CORE_NPOS);
}

static void test_a_ticket_without_a_name_or_with_a_bad_price(ctest_t *test) {
    draft_form_kit_open(TEXT_PRICES);
    draft_form_kit_now.event.ticket_count = 0;
    memset(draft_form_kit_now.tickets, 0, sizeof draft_form_kit_now.tickets);
    draft_form_kit_ticket_add(&(draft_form_kit_ticket){"Broken", "Broken", -1, 0});
    draft_form_kit_text_is(test, "");
    draft_form_kit_ticket_add(&(draft_form_kit_ticket){"", "", 5, 0});
    draft_form_kit_text_is(test, "Tickets: 0.05 EUR / person");
}

static void test_sentences_stand_on_their_own_lines(ctest_t *test) {
    draft_form_kit_open(TEXT_SHORT | TEXT_FULL);
    draft_form_kit_now.event.short_description_en =
        draft_form_kit_slice(" First. Second!  Third? fourth \xE2\x80\x94 a.m. 5\r\n"
                             "Fifth \xE2\x80\x93 end. Ёлка ", 512u);
    draft_form_kit_now.event.description_en = draft_form_kit_slice("One. Two \xE2\x80\x94 three.", 4096u);
    draft_form_kit_text_is(test, "First.\nSecond!\nThird? fourth - a.m. 5\nFifth - end.\nЁлка\n\nOne. Two - three.");
}

static void test_no_dress_code_is_said_in_words(ctest_t *test) {
    static const char *const none[] = {"none", "None.", "No Dress Code.", "НЯМА", "без дрескод"};
    for (size_t index = 0; index < sizeof none / sizeof none[0]; index++) {
        draft_form_kit_open(TEXT_DRESS);
        draft_form_kit_two_languages("bg", "en");
        draft_form_kit_now.event.dress_code = draft_form_kit_slice(none[index], CALENDAR_DRESS_CODE_MAX);
        draft_form_kit_now.event.dress_code_bg = draft_form_kit_slice(none[index], CALENDAR_DRESS_CODE_BG_MAX);
        draft_form_kit_text_is(test, "Без дрескод\n\n---\n\nNo dress code");
    }
    draft_form_kit_open(TEXT_DRESS);
    draft_form_kit_now.event.dress_code = draft_form_kit_slice("None of the usual", CALENDAR_DRESS_CODE_MAX);
    draft_form_kit_text_is(test, "Dress code: None of the usual");
}

static void test_a_title_is_one_line_and_not_rewritten(ctest_t *test) {
    draft_form_kit_open(TEXT_TITLE | TEXT_DATE);
    draft_form_kit_now.event.name = draft_form_kit_slice(" Lamps \xE2\x80\x93 I. Night\nTwo \xF0\x9F\x8E\x89 ", CALENDAR_TEXT_MAX);
    draft_form_kit_text_is(test, "8.11 | 18:00\nLamps \xE2\x80\x93 I. Night Two \xF0\x9F\x8E\x89");
}

static void test_a_long_text_uses_the_words_of_the_shared_formatter(ctest_t *test) {
    static post_event event;
    static post_ticket_row ticket;
    static char expected[POST_TEXT_OUTPUT_MAX + 1u];
    const uint8_t parts = TEXT_ALL - TEXT_FULL;
    for (uint8_t month = 1u; month <= 12u; month++) {
        post_limits limits = {.show_prices = 1u, .language = month % 2u == 0 ? POST_LANG_BG : POST_LANG_EN};
        draft_form_kit_open(parts);
        draft_form_kit_two_languages(month % 2u == 0 ? "bg" : "en", "\0\0");
        draft_form_kit_now.form.date_style = 1u;
        draft_form_kit_now.event.start_utc = draft_form_kit_utc((draft_form_kit_when){2027, month, month, 9, 5});
        draft_form_kit_now.event.ticket_count = 1u;
        memcpy(&ticket, &draft_form_kit_now.tickets[0], sizeof ticket);
        event = (post_event){.name = core_str_from_cstr("Lantern Night"), .djs = core_str_from_cstr("DJ Nova\nDJ Kestrel"),
                             .short_description_en = core_str_from_cstr("A quiet evening."),
                             .short_description_bg = core_str_from_cstr("Тиха вечер."),
                             .dress_code = core_str_from_cstr("Warm colours."),
                             .dress_code_bg = core_str_from_cstr("Топли цветове."), .tickets = &ticket, .ticket_count = 1u};
        CHECK(test, posting_zone_local_date(&draft_form_kit_now.zone, draft_form_kit_now.event.start_utc, &event.start_local));
        post_text_result result = post_format_text(&event, &limits, expected, POST_TEXT_OUTPUT_MAX);
        CHECK_EQ_I64(test, result.status, POST_OK);
        expected[result.length] = '\0';
        draft_form_kit_text_is(test, expected);
    }
}

CTEST_SUITE("draft_form_text",
            {"each_part_alone", test_each_part_alone},
            {"all_parts_in_english_with_a_short_date", test_all_parts_in_english_with_a_short_date},
            {"all_parts_in_bulgarian_with_a_long_date", test_all_parts_in_bulgarian_with_a_long_date},
            {"two_languages_read_like_the_weekly_post", test_two_languages_read_like_the_weekly_post},
            {"a_second_language_without_texts_keeps_date_and_title",
             test_a_second_language_without_texts_keeps_date_and_title},
            {"the_same_language_twice_is_one_block", test_the_same_language_twice_is_one_block},
            {"a_line_stands_only_between_two_texts", test_a_line_stands_only_between_two_texts},
            {"a_link_stands_last_in_each_language", test_a_link_stands_last_in_each_language},
            {"a_bad_link_makes_no_draft", test_a_bad_link_makes_no_draft},
            {"missing_facts_leave_no_empty_label", test_missing_facts_leave_no_empty_label},
            {"prices_off_means_no_ticket_text", test_prices_off_means_no_ticket_text},
            {"a_ticket_without_a_name_or_with_a_bad_price", test_a_ticket_without_a_name_or_with_a_bad_price},
            {"sentences_stand_on_their_own_lines", test_sentences_stand_on_their_own_lines},
            {"no_dress_code_is_said_in_words", test_no_dress_code_is_said_in_words},
            {"a_title_is_one_line_and_not_rewritten", test_a_title_is_one_line_and_not_rewritten},
            {"a_long_text_uses_the_words_of_the_shared_formatter",
             test_a_long_text_uses_the_words_of_the_shared_formatter})
