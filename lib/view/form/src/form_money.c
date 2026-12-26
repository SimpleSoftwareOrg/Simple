#include "lib/view/form/form_read.h"
#include "lib/view/form/src/form_amount.h"
#include "lib/view/form/src/form_text.h"

enum { CENTS_PER_EURO = 100, GROUP_OF_THOUSANDS = 3, DIGITS_ROOM = 24, DECIMAL_BASE = 10 };

static const char money_unreadable[] = "Write an amount, for example 45,50.";
static const char money_parted[] = "Write 1250 or 1250,00: at most two places after the comma, no sign for thousands.";
static const char *const currency_marks[] = {"\xe2\x82\xac", "EUR"};

static core_str_t without_currency(core_str_t text) {
    for (size_t index = 0; index < sizeof currency_marks / sizeof currency_marks[0]; index++) {
        core_str_t mark = core_str_from_cstr(currency_marks[index]);
        core_str_t tail = {NULL, mark.len};
        if (text.len < mark.len) continue;
        tail.ptr = text.ptr + text.len - mark.len;
        if (core_str_eq(tail, mark)) return form_trimmed((core_str_t){text.ptr, text.len - mark.len});
    }
    return text;
}

static void put_thousands(core_buf_t *shown, uint64_t number) {
    char reversed[DIGITS_ROOM];
    size_t count = 0;
    do {
        reversed[count] = form_digit_sign(number);
        count++;
        number /= DECIMAL_BASE;
    } while (number != 0);
    for (size_t index = count; index > 0; index--) {
        core_buf_put_char(shown, reversed[index - 1]);
        if (index > 1 && (index - 1) % GROUP_OF_THOUSANDS == 0) core_buf_put_char(shown, ',');
    }
}

static void put_typed(core_buf_t *line, int64_t cents) {
    uint64_t size = cents < 0 ? (uint64_t)0 - (uint64_t)cents : (uint64_t)cents;
    uint64_t rest = size % CENTS_PER_EURO;
    if (cents < 0) core_buf_put_char(line, '-');
    form_say_u64(line, size / CENTS_PER_EURO);
    core_buf_put_char(line, ',');
    core_buf_put_char(line, form_digit_sign(rest / DECIMAL_BASE));
    core_buf_put_char(line, form_digit_sign(rest));
    form_say_text(line, " \xe2\x82\xac");
}

bool form_money_show(int64_t cents, core_buf_t *shown) {
    uint64_t size = cents < 0 ? (uint64_t)0 - (uint64_t)cents : (uint64_t)cents;
    uint64_t rest = size % CENTS_PER_EURO;
    if (cents < 0) core_buf_put_char(shown, '-');
    put_thousands(shown, size / CENTS_PER_EURO);
    core_buf_put_char(shown, '.');
    core_buf_put_char(shown, form_digit_sign(rest / DECIMAL_BASE));
    core_buf_put_char(shown, form_digit_sign(rest));
    form_say_text(shown, " \xe2\x82\xac");
    return !core_buf_overflow(shown);
}

static form_rc money_limit(form_sentence *said, const char *which, int64_t cents) {
    core_buf_t line;
    form_say_start(said, &line);
    form_say_text(&line, which);
    put_typed(&line, cents);
    form_say_text(&line, ".");
    return FORM_FAULT;
}

static form_rc money_judged(form_amount_rc result, const form_amount *amount, const form_range *range,
                            form_sentence *said) {
    if (result == FORM_AMOUNT_UNREADABLE) return form_fault(said, money_unreadable);
    if (result == FORM_AMOUNT_PARTED) return form_fault(said, money_parted);
    if (result == FORM_AMOUNT_HUGE && amount->minus) return money_limit(said, "At least ", range->low);
    if (result == FORM_AMOUNT_HUGE) return money_limit(said, "At most ", range->high);
    if (amount->units < range->low) return money_limit(said, "At least ", range->low);
    if (amount->units > range->high) return money_limit(said, "At most ", range->high);
    return FORM_READ;
}

form_rc form_read_money(core_str_t typed, const form_range *cents_range, int64_t *cents, form_sentence *said) {
    core_str_t bare = {NULL, 0};
    form_amount amount;
    form_amount_rc result = FORM_AMOUNT_UNREADABLE;
    form_rc opened = form_open(typed, cents_range->required, &bare, said);
    if (opened != FORM_READ) return opened;
    result = form_amount_parse(without_currency(bare), FORM_MONEY_PLACES, &amount);
    opened = money_judged(result, &amount, cents_range, said);
    if (opened == FORM_READ) *cents = amount.units;
    return opened;
}
