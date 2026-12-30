#include "lib/base/core/parse.h"
#include "lib/base/core/units.h"
#include "lib/fmt/cardform/src/cardform_internal.h"

enum { SMALL_MOST = 9999, WHOLE_DIGITS = 15, PART_DIGITS = 6, MONTH_AT = 5, DAY_AT = 8, HOUR_AT = 11, MINUTE_AT = 14 };
enum { PAIR_DIGITS = 2, MONTHS = 12, LONGEST_MONTH = 31 };

static core_str_t rest_of(const cardform_scan *scan) {
    return (core_str_t){scan->line.ptr + scan->place, scan->line.len - scan->place};
}

static bool refuse_value(const cardform_scan *scan, const cardform_line *line, cardform_reason reason, size_t behind) {
    return cardform_refuse(scan, reason, scan->place + behind, cardform_rows[line->field].expected);
}

static unsigned char sign_at(core_str_t text, size_t place) {
    return (unsigned char)text.ptr[place];
}

static bool is_digit(unsigned char sign) {
    return sign >= '0' && sign <= '9';
}

static bool is_letter(unsigned char sign) {
    return (sign >= 'a' && sign <= 'z') || (sign >= 'A' && sign <= 'Z');
}

bool cardform_claims_quote(core_str_t text) {
    static const char small[] = "quote";
    static const char large[] = "QUOTE";
    size_t length = sizeof small - 1u;
    if (text.len < length) return false;
    for (size_t place = 0; place < length; place++) {
        if (text.ptr[place] != small[place] && text.ptr[place] != large[place]) return false;
    }
    if (text.len == length) return true;
    unsigned char next = sign_at(text, length);
    return !is_letter(next) && !is_digit(next) && next != '_';
}

static uint64_t number_of(core_str_t text, uint64_t most) {
    uint64_t number = 0;
    if (text.len == 0 || text.ptr[0] == '0' || !core_parse_u64(text, &number)) return 0;
    return number <= most ? number : 0;
}

static bool read_number(cardform_scan *scan, cardform_line *line, uint64_t most) {
    line->number = number_of(rest_of(scan), most);
    return line->number != 0 || refuse_value(scan, line, CARDFORM_BAD_NUMBER, 0);
}

static size_t digits_at(core_str_t text, size_t start) {
    size_t place = start;
    while (place < text.len && is_digit(sign_at(text, place))) place++;
    return place - start;
}

static bool part_valid(core_str_t text, size_t dot) {
    size_t digits = digits_at(text, dot + 1u);
    return text.ptr[dot] == '.' && digits > 0 && digits <= PART_DIGITS && dot + 1u + digits == text.len;
}

static bool decimal_valid(core_str_t text) {
    size_t start = text.len > 0 && text.ptr[0] == '-' ? 1u : 0u;
    size_t digits = digits_at(text, start);
    if (digits == 0 || digits > WHOLE_DIGITS || (digits > 1u && text.ptr[start] == '0')) return false;
    return start + digits == text.len || part_valid(text, start + digits);
}

static bool pair_within(core_str_t text, size_t place, uint64_t least, uint64_t most) {
    uint64_t number = 0;
    return core_parse_u64((core_str_t){text.ptr + place, PAIR_DIGITS}, &number) && number >= least && number <= most;
}

static bool time_valid(core_str_t text) {
    static const char shape[] = "0000-00-00T00:00Z";
    if (text.len != sizeof shape - 1u) return false;
    for (size_t place = 0; place < text.len; place++) {
        if (shape[place] == '0' ? !is_digit(sign_at(text, place)) : text.ptr[place] != shape[place]) return false;
    }
    return pair_within(text, MONTH_AT, 1, MONTHS) && pair_within(text, DAY_AT, 1, LONGEST_MONTH) && pair_within(text, HOUR_AT, 0, CORE_HOURS_PER_DAY - 1) &&
           pair_within(text, MINUTE_AT, 0, CORE_MINUTES_PER_HOUR - 1);
}

static bool read_quote(cardform_scan *scan, cardform_line *line, cardform_type type) {
    core_str_t rest = rest_of(scan);
    core_str_t mark = core_str_from_cstr("quote ");
    if (type != CARDFORM_TYPE_PLAIN && core_str_starts_with(rest, mark)) {
        line->quote = number_of((core_str_t){rest.ptr + mark.len, rest.len - mark.len}, INT64_MAX);
    }
    return line->quote != 0 || refuse_value(scan, line, CARDFORM_BAD_QUOTE, 0);
}

static bool read_raw(cardform_scan *scan, cardform_line *line) {
    line->text = rest_of(scan);
    if (line->text.len > CARDFORM_TEXT_BYTES) return refuse_value(scan, line, CARDFORM_LONG_TEXT, CARDFORM_TEXT_BYTES);
    if (line->text.len > 0 || scan->line.ptr[scan->place - 1u] != ' ') return true;
    return cardform_refuse(scan, CARDFORM_BAD_SPACE, scan->place - 1u, cardform_rows[line->field].expected);
}

static bool read_text(cardform_scan *scan, cardform_line *line, cardform_type type) {
    core_str_t rest = rest_of(scan);
    if (cardform_claims_quote(rest)) return read_quote(scan, line, type);
    if (type == CARDFORM_TYPE_RAW) return read_raw(scan, line);
    if (rest.len == 0) return refuse_value(scan, line, CARDFORM_NO_TEXT, 0);
    if (rest.len > CARDFORM_TEXT_BYTES) return refuse_value(scan, line, CARDFORM_LONG_TEXT, CARDFORM_TEXT_BYTES);
    if (rest.ptr[0] == ' ') return refuse_value(scan, line, CARDFORM_BAD_SPACE, 0);
    if (rest.ptr[rest.len - 1u] == ' ') return refuse_value(scan, line, CARDFORM_BAD_SPACE, rest.len - 1u);
    line->text = rest;
    return true;
}

static bool read_row(cardform_scan *scan, cardform_line *line) {
    core_str_t number;
    bool more = core_str_split_once(rest_of(scan), core_str_from_cstr(" "), &number, NULL);
    line->number = number_of(number, INT64_MAX);
    if (line->number == 0) return refuse_value(scan, line, CARDFORM_BAD_NUMBER, 0);
    scan->place += number.len + (more ? 1u : 0u);
    return read_text(scan, line, CARDFORM_TYPE_ROW);
}

static bool read_signs(cardform_scan *scan, cardform_line *line, bool decimal) {
    line->text = rest_of(scan);
    if (decimal) return decimal_valid(line->text) || refuse_value(scan, line, CARDFORM_BAD_VALUE, 0);
    return time_valid(line->text) || refuse_value(scan, line, CARDFORM_BAD_TIME, 0);
}

bool cardform_read_value(cardform_scan *scan, cardform_line *line) {
    cardform_type type = cardform_rows[line->field].type;
    switch (type) {
    case CARDFORM_TYPE_NUMBER: return read_number(scan, line, INT64_MAX);
    case CARDFORM_TYPE_SMALL: return read_number(scan, line, SMALL_MOST);
    case CARDFORM_TYPE_DECIMAL: return read_signs(scan, line, true);
    case CARDFORM_TYPE_TIME: return read_signs(scan, line, false);
    case CARDFORM_TYPE_ROW: return read_row(scan, line);
    default: return read_text(scan, line, type);
    }
}
