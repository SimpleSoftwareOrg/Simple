#include "lib/view/form/form_read.h"
#include "lib/view/form/src/form_amount.h"
#include "lib/view/form/src/form_text.h"

enum { THOUSANDTHS = 1000, DECIMAL_BASE = 10, FRACTION_FIRST = 100, NUMBER_DIGITS_MOST = 18 };

static const char decimal_unreadable[] = "Write a number, for example 0,5.";
static const char decimal_parted[] = "Write 1250 or 1250,00: at most two places after the comma, no sign for thousands.";
static const char decimal_parted_three[] =
    "Write 1250 or 1250,00: at most three places after the comma, no sign for thousands.";
static const char number_unreadable[] = "Write a whole number.";

static void put_signed(core_buf_t *line, int64_t number) {
    if (number < 0) core_buf_put_char(line, '-');
    form_say_u64(line, number < 0 ? (uint64_t)0 - (uint64_t)number : (uint64_t)number);
}

static void put_thousandths(core_buf_t *line, int64_t value) {
    uint64_t size = value < 0 ? (uint64_t)0 - (uint64_t)value : (uint64_t)value;
    uint64_t rest = size % THOUSANDTHS;
    if (value < 0) core_buf_put_char(line, '-');
    form_say_u64(line, size / THOUSANDTHS);
    if (rest != 0) core_buf_put_char(line, ',');
    for (uint64_t unit = FRACTION_FIRST; rest != 0; unit /= DECIMAL_BASE) {
        core_buf_put_char(line, form_digit_sign(rest / unit));
        rest %= unit;
    }
}

static form_rc decimal_limit(form_sentence *said, const char *which, int64_t thousandths) {
    core_buf_t line;
    form_say_start(said, &line);
    form_say_text(&line, which);
    put_thousandths(&line, thousandths);
    form_say_text(&line, ".");
    return FORM_FAULT;
}

static form_rc decimal_judged(form_amount_rc result, const form_amount *amount, const form_decimal_rule *rule,
                              form_sentence *said) {
    const form_range *range = &rule->thousandths;
    if (result == FORM_AMOUNT_UNREADABLE) return form_fault(said, decimal_unreadable);
    if (result == FORM_AMOUNT_PARTED) return form_fault(said, rule->places == FORM_DECIMAL_PLACES_MOST ? decimal_parted_three : decimal_parted);
    if (result == FORM_AMOUNT_HUGE && amount->minus) return decimal_limit(said, "At least ", range->low);
    if (result == FORM_AMOUNT_HUGE) return decimal_limit(said, "At most ", range->high);
    if (amount->units < range->low) return decimal_limit(said, "At least ", range->low);
    if (amount->units > range->high) return decimal_limit(said, "At most ", range->high);
    return FORM_READ;
}

form_rc form_read_decimal(core_str_t typed, const form_decimal_rule *rule, int64_t *thousandths, form_sentence *said) {
    core_str_t bare = {NULL, 0};
    form_amount amount;
    form_amount_rc result = FORM_AMOUNT_UNREADABLE;
    uint8_t places = rule->places == FORM_DECIMAL_PLACES_MOST ? FORM_DECIMAL_PLACES_MOST : FORM_MONEY_PLACES;
    form_rc opened = form_open(typed, rule->thousandths.required, &bare, said);
    if (opened != FORM_READ) return opened;
    result = form_amount_parse(bare, places, &amount);
    if (result == FORM_AMOUNT_READ && places == FORM_MONEY_PLACES) amount.units *= DECIMAL_BASE;
    opened = decimal_judged(result, &amount, rule, said);
    if (opened == FORM_READ) *thousandths = amount.units;
    return opened;
}

static bool whole_parse(core_str_t text, int64_t *number) {
    int64_t value = 0;
    size_t first = text.len > 0 && text.ptr[0] == '-' ? 1 : 0;
    if (text.len == first || text.len - first > NUMBER_DIGITS_MOST) return false;
    for (size_t place = first; place < text.len; place++) {
        uint32_t digit = form_digit_of(text.ptr[place]);
        if (digit == FORM_NOT_DIGIT) return false;
        value = value * DECIMAL_BASE + digit;
    }
    *number = first == 1 ? -value : value;
    return true;
}

static form_rc number_outside(form_sentence *said, const form_range *range) {
    core_buf_t line;
    form_say_start(said, &line);
    form_say_text(&line, "Between ");
    put_signed(&line, range->low);
    form_say_text(&line, " and ");
    put_signed(&line, range->high);
    form_say_text(&line, ".");
    return FORM_FAULT;
}

form_rc form_read_number(core_str_t typed, const form_range *range, int64_t *number, form_sentence *said) {
    core_str_t bare = {NULL, 0};
    int64_t value = 0;
    form_rc opened = form_open(typed, range->required, &bare, said);
    if (opened != FORM_READ) return opened;
    if (!whole_parse(bare, &value)) return form_fault(said, number_unreadable);
    if (value < range->low || value > range->high) return number_outside(said, range);
    *number = value;
    return FORM_READ;
}
