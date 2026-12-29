#include <stddef.h>
#include <stdint.h>
#include <stdio.h>
#include <string.h>

#include "ctest/ctest.h"
#include "systems/posting/editorial/text_dates/text_dates.h"

enum { TEXT_DATES_NUMBERS_NEAR = 20810, TEXT_DATES_NUMBERS_DAYS = 31, TEXT_DATES_NUMBERS_ENDINGS = 4, TEXT_DATES_NUMBERS_ROOM = 32 };

typedef struct text_dates_numbers_case {
    const char *text;
    uint32_t count;
} text_dates_numbers_case;

static const text_dates_numbers_case TEXT_DATES_NUMBERS_AFTER_MONTH[] = {
    {"December 5 - 20 euros at the door", 1u},
    {"January 9 - 20 euros", 1u},
    {"January 9 – 21+ only", 1u},
    {"January 9 - 21 and over", 1u},
    {"December 5 to 10 guests per table", 1u},
    {"January 9 - 10 DJs, two floors", 1u},
    {"January 9 & 10 more DJs", 1u},
    {"January 9 - 22 o'clock", 1u},
    {"January 9 - 22h", 1u},
    {"January 9 - 22 Uhr", 1u},
    {"January 9 – 15 лева", 1u},
    {"January 9 - 15 лв", 1u},
    {"Januar 9 - 15 Euro", 1u},
    {"Juli 9 bis 12 Uhr", 1u},
};

static const text_dates_numbers_case TEXT_DATES_NUMBERS_PRICES[] = {
    {"Entry 10/12 euros", 0u},
    {"Вход 10/12 лв", 0u},
    {"Вход 10-12.10 лв.", 0u},
    {"Вход 8/10.12 лева", 0u},
    {"Entry 10-12.10 euros", 0u},
    {"Eintritt 10-12.10 Euro", 0u},
    {"Einlass 20-22.10 Uhr", 0u},
    {"Einlass 20.10 Uhr", 0u},
    {"тел. 02/10.11.12", 0u},
    {"тел. 0888/10.11.12", 0u},
    {"tel 0888 10-11.12", 0u},
    {"Call 0888-10-11-12", 0u},
    {"+359 88 10/11.12", 0u},
    {"Резервации 088 12.12.12", 0u},
    {"от 20 до 22.30", 0u},
    {"от 20 до 22.10 ч.", 0u},
    {"doors 10-11.12 h", 0u},
    {"възраст 18-21", 0u},
    {"ages 18/21", 0u},
    {"open 24/7", 0u},
    {"18+ / 21+", 0u},
    {"table 5 may enter", 0u},
    {"Tables 5 to 8 may enter first", 0u},
    {"up to 10 may dance", 0u},
    {"2-1.5 l", 0u},
    {"0.5/0.7 l", 0u},
    {"5/10.10 лв", 0u},
};

static const text_dates_numbers_case TEXT_DATES_NUMBERS_OTHERS[] = {
    {"Коктейли 10-12.12 €", 0u},
    {"Cocktails 9/11.10 EUR", 0u},
    {"VVK 10.-/12.- Euro", 0u},
    {"VVK 10.-/12.12 Euro", 0u},
    {"VVK 10.-/AK 12.-", 0u},
    {"DJ Mar 10 hours set", 0u},
    {"DJ Juli 20 Euro", 0u},
    {"9/10 точки от 10/10", 0u},
    {"rated 9.5/10.0", 0u},
    {"rated 9/10.", 0u},
    {"скала 1-10.10", 2u},
    {"BPM 10-12.5", 0u},
    {"2+1/3+1", 0u},
    {"DJs 10/11/12", 0u},
    {"until 5.30/6.30", 0u},
    {"от 10.30/11.30", 0u},
    {"at 10.10/11.10 pm", 0u},
    {"-10% до 10.10", 1u},
    {"31.12 am See", 1u},
    {"маса 5 май е свободна", 0u},
    {"-20/-30%", 0u},
    {"happy hour 10.10-11.10 h", 0u},
    {"happy hour 10.10-11.10 ч.", 0u},
    {"happy hour 10.10-11.10", 2u},
    {"price 10.10-12.10 lv", 0u},
    {"price 10.10/12.10 лв", 0u},
    {"цена 10.10-12.10 €", 0u},
    {"9.12-10.12 €", 0u},
    {"Tickets 5+", 0u},
    {"doors 20.10+", 0u},
    {"Ticket 12.10 euros", 0u},
    {"doors 10.11 o'clock", 0u},
    {"22:00 31.12 party", 1u},
    {"12 31.12", 1u},
    {"rated 11/10", 1u},
    {"30/31.12.2026", 2u},
    {"10.12-11.12.", 2u},
};

static const text_dates_numbers_case TEXT_DATES_NUMBERS_TOUCHED[] = {
    {"\xD0\xB0" "31.12", 0u},
    {"\xC3\x80" "31.12", 0u},
    {"\xE2\x82\xAC" "31.12", 0u},
    {"\xF0\x9F\x8E\x89" "31.12", 1u},
    {"\xC1\xA1" "31.12", 1u},
    {"\xE0\x83\x80" "31.12", 1u},
    {"\xF0\x80\x90\xB0" "31.12", 1u},
    {"\xF0\x82\x82\xAC" "31.12", 1u},
    {"\xED\xA0\x80" "31.12", 1u},
    {"\xF4\x90\x80\x80" "31.12", 1u},
    {"\xB0" "31.12", 1u},
    {"31.12" "\xD0\xB0", 0u},
    {"31.12" "\xD0", 1u},
    {"31.12" "\xC1\xA1", 1u},
    {"31.12" "\xE0\x83\x80", 1u},
};

typedef struct text_dates_numbers_language {
    const char *endings[TEXT_DATES_NUMBERS_ENDINGS];
    const char *letters;
    const char *right;
    const char *month;
} text_dates_numbers_language;

static const text_dates_numbers_language TEXT_DATES_NUMBERS_ENGLISH = {
    .endings = {"st", "nd", "rd", "th"}, .letters = "snrt", .right = "snrttttttttttttttttt" "snrttttttt" "s", .month = "May"};
static const text_dates_numbers_language TEXT_DATES_NUMBERS_BULGARIAN = {
    .endings = {"-ви", "-ри", "-ти", "-ми"}, .letters = "vrtm", .right = "vrtttt**tttttttttttt" "vrtttt**tt" "v", .month = "май"};

static void text_dates_numbers_check(ctest_t *test, const text_dates_numbers_case *rows, size_t count) {
    for (size_t row = 0u; row < count; row++) {
        const text_dates_ask ask = {.text = core_str_from_cstr(rows[row].text), .near_day = TEXT_DATES_NUMBERS_NEAR};
        text_dates_out out;
        text_dates_find(&ask, &out);
        CHECK_EQ_U64(test, out.count, rows[row].count);
        if (out.count != rows[row].count) CHECK_EQ_STR(test, rows[row].text, "read as written");
    }
}

static void text_dates_numbers_after_a_month(ctest_t *test) {
    text_dates_numbers_check(test, TEXT_DATES_NUMBERS_AFTER_MONTH, sizeof TEXT_DATES_NUMBERS_AFTER_MONTH / sizeof TEXT_DATES_NUMBERS_AFTER_MONTH[0]);
}

static void text_dates_numbers_prices_and_phones(ctest_t *test) {
    text_dates_numbers_check(test, TEXT_DATES_NUMBERS_PRICES, sizeof TEXT_DATES_NUMBERS_PRICES / sizeof TEXT_DATES_NUMBERS_PRICES[0]);
}

static void text_dates_numbers_marks_and_hours(ctest_t *test) {
    text_dates_numbers_check(test, TEXT_DATES_NUMBERS_OTHERS, sizeof TEXT_DATES_NUMBERS_OTHERS / sizeof TEXT_DATES_NUMBERS_OTHERS[0]);
}

static void text_dates_numbers_characters_that_touch(ctest_t *test) {
    text_dates_numbers_check(test, TEXT_DATES_NUMBERS_TOUCHED, sizeof TEXT_DATES_NUMBERS_TOUCHED / sizeof TEXT_DATES_NUMBERS_TOUCHED[0]);
}

static void text_dates_numbers_endings(ctest_t *test, const text_dates_numbers_language *language) {
    for (uint32_t day = 1u; day <= TEXT_DATES_NUMBERS_DAYS; day++) {
        for (size_t ending = 0u; ending < TEXT_DATES_NUMBERS_ENDINGS; ending++) {
            char text[TEXT_DATES_NUMBERS_ROOM];
            const char right = language->right[day - 1u];
            const bool is_right = right == language->letters[ending] || (right == '*' && ending >= 2u);
            (void)snprintf(text, sizeof text, "%u%s %s", day, language->endings[ending], language->month);
            const text_dates_numbers_case row = {text, is_right ? 1u : 0u};
            text_dates_numbers_check(test, &row, 1u);
        }
    }
}

static void text_dates_numbers_every_day_and_ending(ctest_t *test) {
    text_dates_numbers_endings(test, &TEXT_DATES_NUMBERS_ENGLISH);
    text_dates_numbers_endings(test, &TEXT_DATES_NUMBERS_BULGARIAN);
}

CTEST_SUITE("text_dates_numbers", {"a_second_number_after_a_month", text_dates_numbers_after_a_month},
            {"prices_and_phones", text_dates_numbers_prices_and_phones}, {"marks_and_hours", text_dates_numbers_marks_and_hours},
            {"characters_that_touch_a_date", text_dates_numbers_characters_that_touch},
            {"every_day_and_ending", text_dates_numbers_every_day_and_ending})
