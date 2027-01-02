#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>
#include <string.h>

#include "lib/base/core/units.h"
#include "lib/fmt/eutime/eutime.h"
#include "systems/money/money/costs_words/costs_words.h"

enum { HUNDREDTHS_OF_ONE = 100 };

static uint32_t folded(char letter) {
    uint32_t code = (unsigned char)letter;
    return code >= 'A' && code <= 'Z' ? code - 'A' + 'a' : code;
}

bool costs_words_same(core_str_t left, core_str_t right) {
    if (left.len != right.len) return false;
    for (size_t index = 0; index < left.len; index++) {
        if (folded(left.ptr[index]) != folded(right.ptr[index])) return false;
    }
    return true;
}

static bool holds_part(core_str_t whole, core_str_t part) {
    if (part.len == 0 || part.len > whole.len) return false;
    for (size_t start = 0; start + part.len <= whole.len; start++) {
        core_str_t piece = {.ptr = whole.ptr + start, .len = part.len};
        if (costs_words_same(piece, part)) return true;
    }
    return false;
}

static uint32_t lines_of(const costs_book *book) {
    return book->n_lines < COSTS_LINES_CAP ? book->n_lines : COSTS_LINES_CAP;
}

core_str_t costs_words_name(const costs_book *book, uint32_t line) {
    if (line == 0 || line > lines_of(book)) return (core_str_t){.ptr = "", .len = 0};
    const costs_line *found = &book->line[line - 1];
    size_t length = found->name_bytes < MONEY_COSTS_NAME_MAX ? found->name_bytes : MONEY_COSTS_NAME_MAX;
    return (core_str_t){.ptr = found->name, .len = length};
}

static uint32_t collect(const costs_book *book, core_str_t name, bool exact, uint32_t *matches) {
    uint32_t count = 0;
    for (uint32_t line = 1; line <= lines_of(book); line++) {
        core_str_t other = costs_words_name(book, line);
        bool fits = exact ? costs_words_same(other, name) : holds_part(other, name);
        if (!fits) continue;
        matches[count] = line;
        count++;
    }
    return count;
}

uint32_t costs_words_find(const costs_book *book, core_str_t name, uint32_t matches[COSTS_WORDS_MATCHES_MAX]) {
    uint32_t count = collect(book, name, true, matches);
    return count != 0 ? count : collect(book, name, false, matches);
}

void costs_words_text(core_buf_t *text, const char *words) {
    core_buf_put_str(text, core_str_from_cstr(words));
}

void costs_words_number(core_buf_t *text, uint64_t number) {
    core_buf_put_u64(text, number);
}

static void two_places(core_buf_t *text, uint64_t hundredths) {
    core_buf_put_u64(text, hundredths / HUNDREDTHS_OF_ONE);
    core_buf_put_char(text, '.');
    core_buf_put_u64(text, (hundredths / CORE_DECIMAL_BASE) % CORE_DECIMAL_BASE);
    core_buf_put_u64(text, hundredths % CORE_DECIMAL_BASE);
}

void costs_words_cents(core_buf_t *text, int64_t cents) {
    if (cents < 0) core_buf_put_char(text, '-');
    two_places(text, cents < 0 ? (uint64_t)(-(cents + 1)) + 1u : (uint64_t)cents);
}

void costs_words_percent(core_buf_t *text, uint32_t hundredths) {
    two_places(text, hundredths);
    costs_words_text(text, " %");
}

void costs_words_quarters(core_buf_t *text, uint32_t quarters) {
    static const char *const fractions[MONEY_COSTS_QUARTERS] = {"", ".25", ".5", ".75"};
    core_buf_put_u64(text, quarters / MONEY_COSTS_QUARTERS);
    costs_words_text(text, fractions[quarters % MONEY_COSTS_QUARTERS]);
}

void costs_words_day(core_buf_t *text, int32_t day) {
    char date[16];
    size_t length = eutime_day_to_text(day, date, sizeof date);
    core_buf_put(text, date, length < sizeof date ? length : 0);
}

enum { MONTHS_OF_A_YEAR = 12 };

void costs_words_long_day(core_buf_t *text, int32_t day) {
    static const char *const weekdays[MONEY_COSTS_WEEKDAYS] = {"Monday", "Tuesday",  "Wednesday", "Thursday",
                                                               "Friday", "Saturday", "Sunday"};
    static const char *const months[MONTHS_OF_A_YEAR] = {"January", "February", "March",     "April",   "May",      "June",
                                           "July",    "August",   "September", "October", "November", "December"};
    int32_t weekday = eutime_weekday(day);
    eutime_date date = eutime_date_of_day(day);
    costs_words_text(text, weekdays[weekday >= 0 && weekday < MONEY_COSTS_WEEKDAYS ? weekday : 0]);
    costs_words_text(text, " ");
    core_buf_put_u64(text, date.day > 0 ? (uint64_t)date.day : 0u);
    costs_words_text(text, " ");
    costs_words_text(text, months[date.month >= 1 && date.month <= MONTHS_OF_A_YEAR ? date.month - 1 : 0]);
}

void costs_words_weekdays(core_buf_t *text, uint8_t days) {
    static const char *const names[MONEY_COSTS_WEEKDAYS] = {"Mon", "Tue", "Wed", "Thu", "Fri", "Sat", "Sun"};
    const char *between = "";
    if (days == MONEY_COSTS_WEEKDAYS_ALL) {
        costs_words_text(text, "every day");
        return;
    }
    for (uint32_t day = 0; day < MONEY_COSTS_WEEKDAYS; day++) {
        if ((days & (1u << day)) == 0) continue;
        costs_words_text(text, between);
        costs_words_text(text, names[day]);
        between = ",";
    }
}

const char *costs_words_how(uint8_t how) {
    static const char *const words[] = {"?", "per person and night", "per person and event", "per hour", "per night",
                                        "per month", "share of the net door"};
    return words[how <= MONEY_COSTS_SHARE_OF_DOOR ? how : 0];
}

const char *costs_words_result(uint8_t result) {
    static const char *const words[] = {"?", "comes again", "set aside, counts but is not spent",
                                        "investment, below the result", "comes once"};
    return words[result <= MONEY_COSTS_IS_ONCE ? result : 0];
}

core_str_t costs_words_stored(const char *place, size_t room) {
    const char *end = memchr(place, 0, room);
    return (core_str_t){.ptr = place, .len = end == NULL ? room : (size_t)(end - place)};
}

void costs_words_kind(core_buf_t *text, const money_venue_venue *venue, const uint8_t series[MONEY_COSTS_ID_BYTES]) {
    if (costs_no_id(series)) {
        costs_words_text(text, "every kind of night");
        return;
    }
    for (size_t index = 0; index < MONEY_VENUE_EVENTS_CAP; index++) {
        const money_venue_event *event = money_venue_event_at(venue, index);
        if (event == NULL || !costs_same_id(event->series, series)) continue;
        costs_words_text(text, "nights like \"");
        core_buf_put_str(text, costs_words_stored(event->name, MONEY_VENUE_TEXT));
        costs_words_text(text, "\"");
        return;
    }
    costs_words_text(text, "a kind of night no longer in the calendar");
}

void costs_words_kind_name(core_buf_t *text, const money_venue_venue *venue, const uint8_t series[MONEY_COSTS_ID_BYTES]) {
    for (size_t index = 0; index < MONEY_VENUE_EVENTS_CAP; index++) {
        const money_venue_event *event = money_venue_event_at(venue, index);
        if (event == NULL || !costs_same_id(event->series, series)) continue;
        core_buf_put_str(text, costs_words_stored(event->name, MONEY_VENUE_TEXT));
        return;
    }
    costs_words_kind(text, venue, series);
}

void costs_words_paid(core_buf_t *text, uint8_t paid) {
    if (paid == MONEY_COSTS_PAID_CASH) costs_words_text(text, ", paid in cash");
    else if (paid == MONEY_COSTS_PAID_BANK) costs_words_text(text, ", paid by bank");
    else costs_words_text(text, ", how it is paid: not known");
}
