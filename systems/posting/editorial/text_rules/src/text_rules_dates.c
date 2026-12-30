#include <string.h>

#include "systems/posting/editorial/text_rules/src/text_rules_internal.h"

static const char *const TEXT_RULES_MONTHS[] = {
    "january", "february", "march", "april", "may", "june",
    "july", "august", "september", "october", "november", "december",
    "jan", "feb", "mar", "apr", "jun", "jul", "aug", "sep", "oct", "nov", "dec",
    "\xD1\x8F\xD0\xBD\xD1\x83\xD0\xB0\xD1\x80\xD0\xB8",
    "\xD1\x84\xD0\xB5\xD0\xB2\xD1\x80\xD1\x83\xD0\xB0\xD1\x80\xD0\xB8",
    "\xD0\xBC\xD0\xB0\xD1\x80\xD1\x82",
    "\xD0\xB0\xD0\xBF\xD1\x80\xD0\xB8\xD0\xBB",
    "\xD0\xBC\xD0\xB0\xD0\xB9",
    "\xD1\x8E\xD0\xBD\xD0\xB8",
    "\xD1\x8E\xD0\xBB\xD0\xB8",
    "\xD0\xB0\xD0\xB2\xD0\xB3\xD1\x83\xD1\x81\xD1\x82",
    "\xD1\x81\xD0\xB5\xD0\xBF\xD1\x82\xD0\xB5\xD0\xBC\xD0\xB2\xD1\x80\xD0\xB8",
    "\xD0\xBE\xD0\xBA\xD1\x82\xD0\xBE\xD0\xBC\xD0\xB2\xD1\x80\xD0\xB8",
    "\xD0\xBD\xD0\xBE\xD0\xB5\xD0\xBC\xD0\xB2\xD1\x80\xD0\xB8",
    "\xD0\xB4\xD0\xB5\xD0\xBA\xD0\xB5\xD0\xBC\xD0\xB2\xD1\x80\xD0\xB8"};

static bool text_rules_match_month_one(text_rules_cursor *cursor, size_t offset, const char *name, size_t *out_end) {
    text_rules_span word = {.bytes = (const uint8_t *)name, .length = strlen(name)};
    size_t end = 0;
    if (!text_rules_match_folded_word(cursor, offset, word, &end)) {
        return false;
    }
    if (!text_rules_right_boundary_ok(cursor->text, end)) {
        return false;
    }
    *out_end = end;
    return true;
}

static size_t text_rules_match_month(text_rules_cursor *cursor, size_t offset) {
    size_t count = sizeof TEXT_RULES_MONTHS / sizeof TEXT_RULES_MONTHS[0];
    for (size_t idx = 0; idx < count; idx++) {
        size_t end = 0;
        if (text_rules_match_month_one(cursor, offset, TEXT_RULES_MONTHS[idx], &end)) {
            return end;
        }
    }
    return 0;
}

static size_t text_rules_skip_optional_year(text_rules_cursor *cursor, size_t after_date) {
    size_t pos = text_rules_skip_horiz(cursor, after_date);
    size_t year_len = 0;
    uint32_t year_val = 0;
    size_t year_end = 0;
    if (pos < cursor->text.length && cursor->text.bytes[pos] == ',') {
        pos = text_rules_skip_horiz(cursor, pos + 1u);
    }
    if (pos == after_date) {
        return after_date;
    }
    year_end = text_rules_read_small_num(cursor, pos, &year_len, &year_val);
    if (year_len == TEXT_RULES_YEAR_DIGITS && text_rules_right_boundary_ok(cursor->text, year_end)) {
        return year_end;
    }
    return after_date;
}

size_t text_rules_exempt_day_month(text_rules_cursor *cursor, size_t after_first, size_t first_len,
                                   uint32_t first_val) {
    size_t month_pos = text_rules_skip_horiz(cursor, after_first);
    size_t month_end = 0;
    if (first_len == 0 || first_len > TEXT_RULES_DAY_DIGITS_MAX || first_val < 1u || first_val > TEXT_RULES_DAY_LAST || month_pos == after_first) {
        return 0;
    }
    month_end = text_rules_match_month(cursor, month_pos);
    if (month_end == 0) {
        return 0;
    }
    return text_rules_skip_optional_year(cursor, month_end);
}

size_t text_rules_exempt_month_day(text_rules_cursor *cursor, size_t offset) {
    size_t month_end = text_rules_match_month(cursor, offset);
    size_t day_pos = 0;
    size_t day_len = 0;
    uint32_t day_val = 0;
    size_t day_end = 0;
    if (month_end == 0) {
        return 0;
    }
    day_pos = text_rules_skip_horiz(cursor, month_end);
    if (day_pos == month_end) {
        return month_end;
    }
    day_end = text_rules_read_small_num(cursor, day_pos, &day_len, &day_val);
    if (day_len == 0 || day_len > TEXT_RULES_DAY_DIGITS_MAX || day_val < 1u || day_val > TEXT_RULES_DAY_LAST ||
        !text_rules_right_boundary_ok(cursor->text, day_end)) {
        return month_end;
    }
    return text_rules_skip_optional_year(cursor, day_end);
}
