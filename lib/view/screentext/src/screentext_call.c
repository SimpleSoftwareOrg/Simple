#include "lib/view/screentext/screentext.h"

enum { PLUS_DIGITS = 6, ZERO_DIGITS = 9, LONG_DIGITS = 9, SEPARATORS_MAX = 2, DOTTED_GROUP = 3 };
enum { DATE_SHORT = 2, DATE_YEAR = 4, DATE_DAYS = 31, DATE_MONTHS = 12, DATE_FIRST_YEAR = 1900, DATE_LAST_YEAR = 2099, TEN = 10 };
enum { DATE_FIRST, DATE_MIDDLE, DATE_LAST, DATE_PIECES };

typedef struct call_across {
    bool dash;
    bool dot;
    bool dates;
} call_across;

typedef struct call_piece {
    size_t start;
    size_t digits;
} call_piece;

uint32_t screentext_sign_at(core_str_t folded, size_t place) {
    return place < folded.len ? (unsigned char)folded.ptr[place] : 0;
}

bool screentext_digit(uint32_t letter) {
    return letter >= '0' && letter <= '9';
}

static size_t call_run(core_str_t text, size_t place) {
    size_t count = 0;
    while (screentext_digit(screentext_sign_at(text, place + count))) count++;
    return count;
}

static uint32_t call_number(core_str_t text, call_piece piece) {
    uint32_t number = 0;
    for (size_t index = 0; index < piece.digits; index++) number = number * TEN + (screentext_sign_at(text, piece.start + index) - '0');
    return number;
}

static bool call_day_and_month(uint32_t one, uint32_t other) {
    uint32_t low = one < other ? one : other;
    uint32_t high = one < other ? other : one;
    return low >= 1 && low <= DATE_MONTHS && high <= DATE_DAYS;
}

static bool call_is_date(core_str_t text, call_piece year, call_piece middle, call_piece other) {
    if (year.digits != DATE_YEAR || middle.digits > DATE_SHORT || other.digits > DATE_SHORT) return false;
    uint32_t written = call_number(text, year);
    return written >= DATE_FIRST_YEAR && written <= DATE_LAST_YEAR && call_day_and_month(call_number(text, middle), call_number(text, other));
}

static size_t call_date(core_str_t text, size_t place) {
    call_piece pieces[DATE_PIECES];
    size_t next = place;
    uint32_t mark = screentext_sign_at(text, place + call_run(text, place));
    if (mark != '/' && mark != '-') return 0;
    for (size_t index = 0; index < DATE_PIECES; index++) {
        if (index > 0 && screentext_sign_at(text, next) != mark) return 0;
        if (index > 0) next++;
        pieces[index] = (call_piece){.start = next, .digits = call_run(text, next)};
        next += pieces[index].digits;
    }
    bool date = call_is_date(text, pieces[DATE_LAST], pieces[DATE_MIDDLE], pieces[DATE_FIRST]) ||
                call_is_date(text, pieces[DATE_FIRST], pieces[DATE_MIDDLE], pieces[DATE_LAST]);
    return date ? next - place : 0;
}

static bool call_between(uint32_t letter, call_across across) {
    if (letter == '-') return across.dash;
    if (letter == '.') return across.dot;
    return letter == ' ' || letter == '(' || letter == ')' || letter == '/';
}

static size_t call_digits(core_str_t text, size_t place, call_across across) {
    size_t count = call_run(text, place);
    size_t next = place + count;
    while (count > 0) {
        size_t group = next;
        while (group < next + SEPARATORS_MAX && call_between(screentext_sign_at(text, group), across)) group++;
        size_t more = call_run(text, group);
        if (more == 0 || (!across.dates && call_date(text, group) > 0)) break;
        count += more;
        next = group + more;
    }
    return count;
}

static bool call_begins(core_str_t text, size_t place) {
    uint32_t letter = screentext_sign_at(text, place);
    uint32_t before = place == 0 ? ' ' : screentext_sign_at(text, place - 1);
    size_t after = place + 1;
    if (screentext_sign_at(text, after) == ' ') after++;
    if (letter == '+') return call_digits(text, after, (call_across){.dash = true, .dot = true, .dates = true}) >= PLUS_DIGITS;
    if (screentext_digit(before) || !screentext_digit(letter)) return false;
    size_t group = call_run(text, place);
    call_across across = {.dash = true, .dot = group >= DOTTED_GROUP};
    if (letter == '0' && group > 1 && before != '-' && call_digits(text, place, across) >= ZERO_DIGITS) return true;
    return call_digits(text, place, (call_across){0}) >= LONG_DIGITS;
}

bool screentext_has_telephone(core_str_t folded) {
    size_t place = 0;
    while (place < folded.len) {
        bool inside = place > 0 && screentext_digit(screentext_sign_at(folded, place - 1));
        size_t date = inside ? 0 : call_date(folded, place);
        if (date == 0 && call_begins(folded, place)) return true;
        place += date > 0 ? date : 1;
    }
    return false;
}
