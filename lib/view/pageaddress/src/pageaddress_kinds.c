#include <stddef.h>

#include "lib/base/core/parse.h"
#include "lib/fmt/eutime/eutime.h"
#include "lib/view/pageaddress/src/pageaddress_internal.h"

enum {
    FIRST_DAY = 18262,
    LAST_DAY = 47481,
    NUMBER_DIGITS = 10,
    ID_BYTES = 36,
    ID_FIRST_DASH = 8,
    ID_SECOND_DASH = 13,
    ID_THIRD_DASH = 18,
    ID_FOURTH_DASH = 23,
    NAME_BYTES = 24,
    OWN_BYTES = 21,
    TILL_DIGITS = 10,
    TILL_PREFIX_BYTES = 4,
    EIK_SHORT_DIGITS = 9,
    EIK_LONG_DIGITS = 13,
    PLACE_DIGITS = 4,
    FORM_BYTES = 32
};

static bool address_is_lower(unsigned char byte) {
    return byte >= 'a' && byte <= 'z';
}

static bool address_is_digit(unsigned char byte) {
    return byte >= '0' && byte <= '9';
}

static bool address_all_digits(core_str_t text) {
    for (size_t index = 0; index < text.len; index++) {
        if (!address_is_digit((unsigned char)text.ptr[index])) return false;
    }
    return text.len > 0;
}

static bool is_small_hex(unsigned char byte) {
    return address_is_digit(byte) || (byte >= 'a' && byte <= 'f');
}

static bool is_night(core_str_t text) {
    int32_t day = 0;
    if (!eutime_day_from_text(text, &day)) return false;
    return day >= FIRST_DAY && day <= LAST_DAY;
}

static bool is_month(core_str_t text) {
    int32_t day = 0;
    if (!eutime_month_from_text(text, &day)) return false;
    return day >= FIRST_DAY;
}

static bool is_number(core_str_t text) {
    uint64_t value = 0;
    if (text.len > NUMBER_DIGITS || !address_all_digits(text) || text.ptr[0] == '0') return false;
    if (!core_parse_u64(text, &value)) return false;
    return value <= UINT32_MAX;
}

static bool id_byte_fits(size_t index, unsigned char byte) {
    bool dash = index == ID_FIRST_DASH || index == ID_SECOND_DASH || index == ID_THIRD_DASH || index == ID_FOURTH_DASH;
    if (dash) return byte == '-';
    return is_small_hex(byte);
}

static bool is_id(core_str_t text) {
    if (text.len != ID_BYTES) return false;
    for (size_t index = 0; index < text.len; index++) {
        if (!id_byte_fits(index, (unsigned char)text.ptr[index])) return false;
    }
    return true;
}

static bool name_byte_fits(unsigned char byte) {
    return address_is_lower(byte) || address_is_digit(byte) || byte == '_';
}

static bool all_name_bytes(core_str_t text, size_t longest) {
    if (text.len == 0 || text.len > longest) return false;
    for (size_t index = 0; index < text.len; index++) {
        if (!name_byte_fits((unsigned char)text.ptr[index])) return false;
    }
    return true;
}

static bool has_two_underscores(core_str_t text) {
    for (size_t index = 1; index < text.len; index++) {
        if (text.ptr[index] == '_' && text.ptr[index - 1] == '_') return true;
    }
    return false;
}

bool pageaddress_is_name(core_str_t text) {
    if (!all_name_bytes(text, NAME_BYTES)) return false;
    return address_is_lower((unsigned char)text.ptr[0]) && !has_two_underscores(text);
}

static bool address_is_own(core_str_t text) {
    return all_name_bytes(text, OWN_BYTES);
}

static bool is_till(core_str_t text) {
    core_str_t digits = text;
    if (core_str_starts_with(text, core_str_from_cstr("new-"))) {
        digits.ptr += TILL_PREFIX_BYTES;
        digits.len -= TILL_PREFIX_BYTES;
    }
    return digits.len <= TILL_DIGITS && address_all_digits(digits);
}

static bool is_eik(core_str_t text) {
    if (text.len != EIK_SHORT_DIGITS && text.len != EIK_LONG_DIGITS) return false;
    return address_all_digits(text);
}

static bool is_place(core_str_t text) {
    if (text.len > PLACE_DIGITS || !address_all_digits(text)) return false;
    return text.len == 1 || text.ptr[0] != '0';
}

static bool is_form(core_str_t text) {
    if (text.len != FORM_BYTES) return false;
    for (size_t index = 0; index < text.len; index++) {
        if (!is_small_hex((unsigned char)text.ptr[index])) return false;
    }
    return true;
}

static bool is_field(core_str_t text) {
    core_str_t head = {NULL, 0};
    core_str_t tail = {NULL, 0};
    if (!core_str_split_once(text, core_str_from_cstr("."), &head, &tail)) return pageaddress_is_name(text);
    return pageaddress_is_name(head) && is_number(tail);
}

static bool is_line(core_str_t text) {
    const core_str_t point = core_str_from_cstr(".");
    core_str_t head = {NULL, 0};
    core_str_t tail = {NULL, 0};
    core_str_t line = {NULL, 0};
    core_str_t version = {NULL, 0};
    if (!core_str_split_once(text, point, &head, &tail)) return is_number(text);
    if (!core_str_split_once(tail, point, &line, &version)) return is_number(head) && is_number(tail);
    return is_number(head) && is_number(line) && is_number(version);
}

typedef struct kind_row {
    const char *word;
    bool (*accepts)(core_str_t text);
    uint16_t longest;
    uint16_t overlaps;
} kind_row;

enum {
    BIT_NIGHT = 1 << PAGEADDRESS_KIND_NIGHT,
    BIT_MONTH = 1 << PAGEADDRESS_KIND_MONTH,
    BIT_NUMBER = 1 << PAGEADDRESS_KIND_NUMBER,
    BIT_ID = 1 << PAGEADDRESS_KIND_ID,
    BIT_NAME = 1 << PAGEADDRESS_KIND_NAME,
    BIT_OWN = 1 << PAGEADDRESS_KIND_OWN,
    BIT_TILL = 1 << PAGEADDRESS_KIND_TILL,
    BIT_EIK = 1 << PAGEADDRESS_KIND_EIK,
    BIT_PLACE = 1 << PAGEADDRESS_KIND_PLACE,
    BIT_FORM = 1 << PAGEADDRESS_KIND_FORM,
    BIT_FIELD = 1 << PAGEADDRESS_KIND_FIELD,
    BIT_LINE = 1 << PAGEADDRESS_KIND_LINE
};

static const kind_row kinds[PAGEADDRESS_KIND_COUNT] = {
    {"{night}", is_night, 10, BIT_NIGHT},
    {"{month}", is_month, 7, BIT_MONTH},
    {"{number}", is_number, NUMBER_DIGITS, BIT_NUMBER | BIT_OWN | BIT_TILL | BIT_EIK | BIT_PLACE | BIT_LINE},
    {"{id}", is_id, ID_BYTES, BIT_ID},
    {"{name}", pageaddress_is_name, NAME_BYTES, BIT_NAME | BIT_OWN | BIT_FIELD},
    {"{own}", address_is_own, OWN_BYTES, BIT_NUMBER | BIT_NAME | BIT_OWN | BIT_TILL | BIT_EIK | BIT_PLACE | BIT_FIELD | BIT_LINE},
    {"{till}", is_till, TILL_PREFIX_BYTES + TILL_DIGITS, BIT_NUMBER | BIT_OWN | BIT_TILL | BIT_EIK | BIT_PLACE | BIT_LINE},
    {"{eik}", is_eik, EIK_LONG_DIGITS, BIT_NUMBER | BIT_OWN | BIT_TILL | BIT_EIK | BIT_LINE},
    {"{place}", is_place, PLACE_DIGITS, BIT_NUMBER | BIT_OWN | BIT_TILL | BIT_PLACE | BIT_LINE},
    {"{form}", is_form, FORM_BYTES, BIT_FORM},
    {"{field}", is_field, NAME_BYTES + 1 + NUMBER_DIGITS, BIT_NAME | BIT_OWN | BIT_FIELD},
    {"{line}", is_line, NUMBER_DIGITS + 1 + NUMBER_DIGITS + 1 + NUMBER_DIGITS, BIT_NUMBER | BIT_OWN | BIT_TILL | BIT_EIK | BIT_PLACE | BIT_LINE},
};

bool pageaddress_kind_accepts(uint8_t kind, core_str_t text) {
    if (kind >= PAGEADDRESS_KIND_COUNT) return false;
    return kinds[kind].accepts(text);
}

uint16_t pageaddress_kind_longest(uint8_t kind) {
    if (kind >= PAGEADDRESS_KIND_COUNT) return 0;
    return kinds[kind].longest;
}

bool pageaddress_kinds_overlap(uint8_t first, uint8_t second) {
    if (first >= PAGEADDRESS_KIND_COUNT || second >= PAGEADDRESS_KIND_COUNT) return false;
    return (kinds[first].overlaps & (1U << second)) != 0;
}

bool pageaddress_kind_find(core_str_t word, uint8_t *kind) {
    for (uint8_t index = 0; index < PAGEADDRESS_KIND_COUNT; index++) {
        if (core_str_eq(word, core_str_from_cstr(kinds[index].word))) {
            *kind = index;
            return true;
        }
    }
    return false;
}
