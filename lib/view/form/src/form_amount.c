#include "lib/view/form/src/form_amount.h"

#include "lib/view/form/form_read.h"
#include "lib/view/form/src/form_text.h"

enum { GROUPS_MOST = 8, GROUP_DIGITS = 3, DIGITS_KEPT = 13, DECIMAL_BASE = 10, PARTED_GROUPS_LEAST = 2, LAST_SPLIT_FROM_END = 2 };

typedef struct form_group {
    uint64_t value;
    uint8_t digits;
    char after;
} form_group;

typedef struct form_groups {
    form_group group[GROUPS_MOST];
    uint32_t count;
} form_groups;

static void group_digit(form_group *group, uint32_t digit) {
    if (group->digits >= DIGITS_KEPT) return;
    group->value = group->value * DECIMAL_BASE + digit;
    group->digits++;
}

static size_t separator_at(core_str_t text, size_t place, char *separator) {
    form_unit unit = form_unit_at(text, place);
    char symbol = text.ptr[place];
    if (unit.sign == FORM_SIGN_SPACE && symbol != '\t') *separator = ' ';
    else if (symbol == '.' || symbol == ',') *separator = symbol;
    else return 0;
    return unit.bytes;
}

static bool groups_step(core_str_t text, size_t *place, form_groups *found) {
    char symbol = text.ptr[*place];
    char separator = '\0';
    size_t used = 0;
    uint32_t digit = form_digit_of(symbol);
    if (digit != FORM_NOT_DIGIT) {
        group_digit(&found->group[found->count - 1], digit);
        *place += 1;
        return true;
    }
    used = separator_at(text, *place, &separator);
    if (used == 0 || found->count >= GROUPS_MOST) return false;
    found->group[found->count - 1].after = separator;
    found->count++;
    *place += used;
    return true;
}

static bool groups_split(core_str_t text, form_groups *found) {
    size_t place = 0;
    *found = (form_groups){.count = 1};
    while (place < text.len) {
        if (!groups_step(text, &place, found)) return false;
    }
    for (uint32_t index = 0; index < found->count; index++) {
        if (found->group[index].digits == 0) return false;
    }
    return true;
}

static bool parted_in_threes(const form_groups *found, uint32_t whole) {
    char separator = found->group[0].after;
    if (whole < PARTED_GROUPS_LEAST) return true;
    if (found->group[0].digits > GROUP_DIGITS || found->group[0].value == 0) return false;
    for (uint32_t index = 1; index < whole; index++) {
        if (found->group[index].digits != GROUP_DIGITS) return false;
        if (index + 1 < whole && found->group[index].after != separator) return false;
    }
    return true;
}

static bool sign_seen_before(const form_groups *found) {
    char last = found->group[found->count - LAST_SPLIT_FROM_END].after;
    for (uint32_t index = 0; index + LAST_SPLIT_FROM_END < found->count; index++) {
        if (found->group[index].after == last) return true;
    }
    return false;
}

static form_amount_rc fraction_of(const form_groups *found, uint8_t places, uint32_t *whole) {
    char last = found->group[found->count > 1 ? found->count - LAST_SPLIT_FROM_END : 0].after;
    *whole = found->count;
    if (last == '\0' || last == ' ') return FORM_AMOUNT_READ;
    if (sign_seen_before(found)) return parted_in_threes(found, found->count) ? FORM_AMOUNT_PARTED : FORM_AMOUNT_UNREADABLE;
    if (found->group[found->count - 1].digits > places) return FORM_AMOUNT_PARTED;
    *whole = found->count - 1;
    return FORM_AMOUNT_READ;
}

static form_amount_rc whole_value(const form_groups *found, uint32_t whole, uint64_t *value) {
    uint32_t digits = 0;
    *value = 0;
    for (uint32_t index = 0; index < whole; index++) {
        digits += found->group[index].digits;
        if (digits > FORM_WHOLE_DIGITS_MOST) return FORM_AMOUNT_HUGE;
        for (uint8_t step = 0; step < found->group[index].digits; step++) *value *= DECIMAL_BASE;
        *value += found->group[index].value;
    }
    return FORM_AMOUNT_READ;
}

static uint64_t fraction_value(const form_groups *found, uint32_t whole, uint8_t places) {
    uint64_t value = 0;
    uint8_t digits = 0;
    if (whole < found->count) {
        value = found->group[whole].value;
        digits = found->group[whole].digits;
    }
    for (; digits < places; digits++) value *= DECIMAL_BASE;
    return value;
}

static uint64_t scale_of(uint8_t places) {
    uint64_t scale = 1;
    for (uint8_t step = 0; step < places; step++) scale *= DECIMAL_BASE;
    return scale;
}

static form_amount_rc groups_value(const form_groups *found, uint8_t places, form_amount *amount) {
    uint32_t whole = 0;
    uint64_t value = 0;
    form_amount_rc result = fraction_of(found, places, &whole);
    if (result != FORM_AMOUNT_READ) return result;
    if (!parted_in_threes(found, whole)) return FORM_AMOUNT_UNREADABLE;
    result = whole_value(found, whole, &value);
    if (result != FORM_AMOUNT_READ) return result;
    value = value * scale_of(places) + fraction_value(found, whole, places);
    amount->units = amount->minus ? -(int64_t)value : (int64_t)value;
    return FORM_AMOUNT_READ;
}

form_amount_rc form_amount_parse(core_str_t text, uint8_t places, form_amount *amount) {
    form_groups found;
    *amount = (form_amount){0};
    if (places > FORM_DECIMAL_PLACES_MOST) return FORM_AMOUNT_UNREADABLE;
    if (text.len > 0 && text.ptr[0] == '-') {
        amount->minus = true;
        text.ptr++;
        text.len--;
    }
    if (text.len == 0 || !groups_split(text, &found)) return FORM_AMOUNT_UNREADABLE;
    return groups_value(&found, places, amount);
}
