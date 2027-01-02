#include <string.h>

#include "lib/fmt/eutime/eutime.h"
#include "lib/view/pressfields/src/pressfields_internal.h"

enum { VALUE_DECIMAL_BASE = 10, VALUE_HOUR_MINUTES = 60, VALUE_DAY_TEXT_BYTES = 10u, VALUE_YEAR_DASH_AT = 4u, VALUE_MONTH_DASH_AT = 7u,
       VALUE_MONTH_TEXT_BYTES = 7u };

static const char VALUE_SHORT[] = "Too short.";
static const char VALUE_CHOOSE[] = "Please choose again.";
static const char VALUE_MONTH[] = "Write a month as 2026-12.";
static const char VALUE_FILL[] = "Please fill this in.";

static form_rc value_fault(form_sentence *said, const char *words) {
    size_t length = strlen(words);
    if (length >= sizeof said->text) length = sizeof said->text - 1u;
    memcpy(said->text, words, length);
    said->text[length] = '\0';
    return FORM_FAULT;
}

static void value_two_digits(core_buf_t *out, uint64_t number) {
    core_buf_put_u64(out, number / VALUE_DECIMAL_BASE % VALUE_DECIMAL_BASE);
    core_buf_put_u64(out, number % VALUE_DECIMAL_BASE);
}

static uint64_t value_size(int64_t number) {
    return number < 0 ? (uint64_t)0 - (uint64_t)number : (uint64_t)number;
}

bool pressfields_put_money(core_buf_t *out, int64_t cents) {
    uint64_t size = value_size(cents);
    if (cents < 0) core_buf_put_char(out, '-');
    core_buf_put_u64(out, size / PRESSFIELDS_CENTS);
    core_buf_put_char(out, '.');
    value_two_digits(out, size % PRESSFIELDS_CENTS);
    return !core_buf_overflow(out);
}

static form_rc value_words(const pressfields_field *field, core_str_t typed, const pressfields_put *put) {
    const form_words_rule rule = {.byte_limit = field->byte_limit, .lines_kept = field->kind == PRESSFIELDS_LONG, .required = field->required};
    core_buf_truncate(put->clean, 0);
    form_rc found = form_read_words(typed, &rule, put->clean, put->said);
    if (found != FORM_READ) return found;
    if (core_buf_len(put->clean) < field->byte_least) return value_fault(put->said, VALUE_SHORT);
    json_w_string(put->writer, core_buf_str(put->clean));
    return FORM_READ;
}

static form_rc value_number(const pressfields_field *field, core_str_t typed, const pressfields_put *put) {
    const form_range range = {.low = field->low, .high = field->high, .required = field->required};
    int64_t number = 0;
    form_rc found = form_read_number(typed, &range, &number, put->said);
    if (found == FORM_READ) json_w_i64(put->writer, number);
    return found;
}

static form_rc value_amount(const pressfields_field *field, core_str_t typed, const pressfields_put *put) {
    const form_range range = {.low = field->low, .high = field->high, .required = field->required};
    const form_decimal_rule decimal = {.thousandths = range, .places = FORM_MONEY_PLACES};
    int64_t number = 0;
    bool money = field->kind == PRESSFIELDS_MONEY;
    form_rc found = money ? form_read_money(typed, &range, &number, put->said) : form_read_decimal(typed, &decimal, &number, put->said);
    if (found != FORM_READ) return found;
    core_buf_truncate(put->clean, 0);
    if (!pressfields_put_money(put->clean, money ? number : number / VALUE_DECIMAL_BASE)) return value_fault(put->said, VALUE_CHOOSE);
    json_w_number_text(put->writer, core_buf_str(put->clean));
    return FORM_READ;
}

static form_rc value_yes(const pressfields_field *field, core_str_t typed, const pressfields_put *put) {
    bool yes = false;
    if (typed.len == 0) return field->required ? value_fault(put->said, VALUE_FILL) : FORM_EMPTY;
    form_rc found = form_read_yes(typed, &yes, put->said);
    if (found == FORM_READ) json_w_bool(put->writer, yes);
    return found;
}

static form_rc value_choice(const pressfields_field *field, core_str_t typed, const pressfields_put *put) {
    core_str_t one = {0};
    if (typed.len == 0) return field->required ? value_fault(put->said, VALUE_FILL) : FORM_EMPTY;
    for (size_t index = 0; index < json_len(field->choices); index++) {
        if (!json_get_str(json_at(field->choices, index), &one) || !core_str_eq(one, typed)) continue;
        json_w_string(put->writer, one);
        return FORM_READ;
    }
    return value_fault(put->said, VALUE_CHOOSE);
}

static form_rc value_day(const pressfields_field *field, core_str_t typed, const pressfields_put *put) {
    char text[PRESSFIELDS_NUMBER_BYTES];
    int32_t day = 0;
    form_rc found = form_read_day(typed, field->required, &day, put->said);
    if (found == FORM_READ) json_w_string(put->writer, (core_str_t){.ptr = text, .len = eutime_day_to_text(day, text, sizeof text)});
    return found;
}

static form_rc value_month(const pressfields_field *field, core_str_t typed, const pressfields_put *put) {
    int32_t first = 0;
    core_str_t bare = core_str_trim(typed);
    if (bare.len == 0) return field->required ? value_fault(put->said, VALUE_FILL) : FORM_EMPTY;
    if (bare.len == VALUE_DAY_TEXT_BYTES && bare.ptr[VALUE_YEAR_DASH_AT] == '-' && bare.ptr[VALUE_MONTH_DASH_AT] == '-') {
        int32_t day = 0;
        if (form_read_day(bare, field->required, &day, put->said) != FORM_READ) return value_fault(put->said, VALUE_MONTH);
        bare.len = VALUE_MONTH_TEXT_BYTES;
    }
    if (!eutime_month_from_text(bare, &first)) return value_fault(put->said, VALUE_MONTH);
    json_w_string(put->writer, bare);
    return FORM_READ;
}

static form_rc value_clock(const pressfields_field *field, core_str_t typed, const pressfields_put *put) {
    uint32_t minute = 0;
    form_rc found = form_read_clock(typed, field->required, &minute, put->said);
    if (found != FORM_READ) return found;
    core_buf_truncate(put->clean, 0);
    value_two_digits(put->clean, minute / VALUE_HOUR_MINUTES);
    core_buf_put_char(put->clean, ':');
    value_two_digits(put->clean, minute % VALUE_HOUR_MINUTES);
    json_w_string(put->writer, core_buf_str(put->clean));
    return FORM_READ;
}

static form_rc value_time(const pressfields_field *field, core_str_t typed, const pressfields_put *put) {
    switch (field->kind) {
    case PRESSFIELDS_DAY: return value_day(field, typed, put);
    case PRESSFIELDS_MONTH: return value_month(field, typed, put);
    case PRESSFIELDS_CLOCK: return value_clock(field, typed, put);
    default: return value_fault(put->said, VALUE_CHOOSE);
    }
}

form_rc pressfields_value(const pressfields_field *field, core_str_t typed, const pressfields_put *put) {
    switch (field->kind) {
    case PRESSFIELDS_WORDS:
    case PRESSFIELDS_LONG: return value_words(field, typed, put);
    case PRESSFIELDS_NUMBER: return value_number(field, typed, put);
    case PRESSFIELDS_DECIMAL:
    case PRESSFIELDS_MONEY: return value_amount(field, typed, put);
    case PRESSFIELDS_YES: return value_yes(field, typed, put);
    case PRESSFIELDS_CHOICE: return value_choice(field, typed, put);
    default: return value_time(field, typed, put);
    }
}
