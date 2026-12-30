#include "lib/base/core/parse.h"
#include "lib/fmt/jutf8/jutf8.h"
#include "systems/posting/editorial/draft_form/src/draft_form_internal.h"

enum { DRAFT_FORM_NO_DRESS_WORDS = 4 };
enum { DRAFT_FORM_DATE_DIGITS = 2, DRAFT_FORM_CLOCK_DIGITS = 2, DRAFT_FORM_YEAR_DIGITS = 4 };

static const draft_form_words draft_form_english = {
    .weekdays = {
        "Mon",
        "Tue",
        "Wed",
        "Thu",
        "Fri",
        "Sat",
        "Sun"
    },
    .months = {
        "Jan",
        "Feb",
        "Mar",
        "Apr",
        "May",
        "Jun",
        "Jul",
        "Aug",
        "Sep",
        "Oct",
        "Nov",
        "Dec"
    },
    .lineup = "Lineup: ",
    .dress = "Dress code: ",
    .no_dress = "No dress code",
    .tickets = "Tickets: ",
    .free = "Free",
    .per_person = " EUR / person",
    .per_couple = " EUR / couple",
    .link = "Details: "
};

static const draft_form_words draft_form_bulgarian = {
    .weekdays = {
        "\xD0\x9F\xD0\xBE\xD0\xBD",
        "\xD0\x92\xD1\x82",
        "\xD0\xA1\xD1\x80",
        "\xD0\xA7\xD0\xB5\xD1\x82",
        "\xD0\x9F\xD0\xB5\xD1\x82",
        "\xD0\xA1\xD1\x8A\xD0\xB1",
        "\xD0\x9D\xD0\xB5\xD0\xB4"
    },
    .months = {
        "\xD1\x8F\xD0\xBD\xD1\x83",
        "\xD1\x84\xD0\xB5\xD0\xB2",
        "\xD0\xBC\xD0\xB0\xD1\x80",
        "\xD0\xB0\xD0\xBF\xD1\x80",
        "\xD0\xBC\xD0\xB0\xD0\xB9",
        "\xD1\x8E\xD0\xBD\xD0\xB8",
        "\xD1\x8E\xD0\xBB\xD0\xB8",
        "\xD0\xB0\xD0\xB2\xD0\xB3",
        "\xD1\x81\xD0\xB5\xD0\xBF",
        "\xD0\xBE\xD0\xBA\xD1\x82",
        "\xD0\xBD\xD0\xBE\xD0\xB5",
        "\xD0\xB4\xD0\xB5\xD0\xBA"
    },
    .lineup = "\xD0\x90\xD1\x80\xD1\x82\xD0\xB8\xD1\x81\xD1\x82\xD0\xB8: ",
    .dress = "\xD0\x94\xD1\x80\xD0\xB5\xD1\x81\xD0\xBA\xD0\xBE\xD0\xB4: ",
    .no_dress = "\xD0\x91\xD0\xB5\xD0\xB7 \xD0\xB4\xD1\x80\xD0\xB5\xD1\x81\xD0\xBA\xD0\xBE\xD0\xB4",
    .tickets = "\xD0\x91\xD0\xB8\xD0\xBB\xD0\xB5\xD1\x82\xD0\xB8: ",
    .free = "\xD0\x91\xD0\xB5\xD0\xB7\xD0\xBF\xD0\xBB\xD0\xB0\xD1\x82\xD0\xBD\xD0\xBE",
    .per_person = " EUR / \xD1\x87\xD0\xBE\xD0\xB2\xD0\xB5\xD0\xBA",
    .per_couple = " EUR / \xD0\xB4\xD0\xB2\xD0\xBE\xD0\xB9\xD0\xBA\xD0\xB0",
    .link = "\xD0\x9F\xD0\xBE\xD0\xB4\xD1\x80\xD0\xBE\xD0\xB1\xD0\xBD\xD0\xBE\xD1\x81\xD1\x82\xD0\xB8: "
};

static const char *const draft_form_no_dress_words[DRAFT_FORM_NO_DRESS_WORDS] = {
    "none", "no dress code", "\xD0\xBD\xD1\x8F\xD0\xBC\xD0\xB0", "\xD0\xB1\xD0\xB5\xD0\xB7 \xD0\xB4\xD1\x80\xD0\xB5\xD1\x81\xD0\xBA\xD0\xBE\xD0\xB4"
};

const draft_form_words *draft_form_words_of(bool bulgarian) {
    return bulgarian ? &draft_form_bulgarian : &draft_form_english;
}

static uint32_t draft_form_letter(core_str_t text, size_t offset, size_t *next) {
    unsigned char lead = (unsigned char)text.ptr[offset];
    unsigned char tail;
    uint32_t place;
    *next = offset + 1u;
    if ((lead != DRAFT_FORM_CYRILLIC_LEAD && lead != DRAFT_FORM_CYRILLIC_NEXT_LEAD) || offset + 1u >= text.len) {
        return (unsigned char)core_ascii_lower(text.ptr[offset]);
    }
    tail = (unsigned char)text.ptr[offset + 1u];
    place = tail & UTF8_CONTINUATION_MASK;
    *next = offset + DRAFT_FORM_CYRILLIC_BYTES;
    if (lead == DRAFT_FORM_CYRILLIC_NEXT_LEAD) return DRAFT_FORM_CYRILLIC_NEXT_FIRST + place;
    return DRAFT_FORM_CYRILLIC_FIRST + place + (draft_form_cyrillic_capital(tail) ? DRAFT_FORM_CYRILLIC_CASE_GAP : 0u);
}

static bool draft_form_same_word(core_str_t text, core_str_t word) {
    size_t left = 0;
    size_t right = 0;
    while (left < text.len && right < word.len) {
        uint32_t mine = draft_form_letter(text, left, &left);
        uint32_t other = draft_form_letter(word, right, &right);
        if (mine != other) return false;
    }
    return left == text.len && right == word.len;
}

bool draft_form_no_dress(core_str_t dress) {
    core_str_t text = dress;
    if (text.len > 0 && text.ptr[text.len - 1u] == '.') text.len -= 1u;
    for (uint32_t index = 0; index < DRAFT_FORM_NO_DRESS_WORDS; index++) {
        if (draft_form_same_word(text, core_str_from_cstr(draft_form_no_dress_words[index]))) return true;
    }
    return false;
}

static void draft_form_put_clock(draft_form_writer *writer, const post_local_date *date) {
    draft_form_put_number(writer, date->hour, DRAFT_FORM_CLOCK_DIGITS);
    draft_form_put_word(writer, ":");
    draft_form_put_number(writer, date->minute, DRAFT_FORM_CLOCK_DIGITS);
}

static void draft_form_put_long_date(draft_form_writer *writer, const post_local_date *date, const draft_form_words *words) {
    if (date->weekday >= DRAFT_FORM_WEEKDAYS || date->month < 1u || date->month > DRAFT_FORM_MONTHS) return;
    draft_form_put_word(writer, words->weekdays[date->weekday]);
    draft_form_put_word(writer, ", ");
    draft_form_put_number(writer, date->day, DRAFT_FORM_DATE_DIGITS);
    draft_form_put_word(writer, " ");
    draft_form_put_word(writer, words->months[date->month - 1u]);
    draft_form_put_word(writer, " ");
    draft_form_put_number(writer, date->year, DRAFT_FORM_YEAR_DIGITS);
    draft_form_put_word(writer, ", ");
    draft_form_put_clock(writer, date);
}

void draft_form_put_date(draft_form_writer *writer, const draft_form_page *page) {
    const post_local_date *date = &page->date;
    if (page->request->form->date_style == EDITORIAL_FORM_DATE_LONG) {
        draft_form_put_long_date(writer, date, draft_form_words_of(page->bulgarian));
        return;
    }
    draft_form_put_number(writer, date->day, 1u);
    draft_form_put_word(writer, ".");
    draft_form_put_number(writer, date->month, DRAFT_FORM_DATE_DIGITS);
    draft_form_put_word(writer, " | ");
    draft_form_put_clock(writer, date);
}
