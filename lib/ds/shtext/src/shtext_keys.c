#include <string.h>

#include "lib/ds/shtext/src/shtext_internal.h"

static size_t skip_blanks(core_str_t line, size_t place) {
    while (place < line.len && shtext_is_blank(shtext_byte(line, place))) place++;
    return place;
}

static size_t step_field(core_str_t line, size_t place, bool stop_at_mark, uint32_t mark) {
    if (mark == SHTEXT_BYTES) {
        place = skip_blanks(line, place);
        while (place < line.len && !shtext_is_blank(shtext_byte(line, place))) place++;
        return place;
    }
    while (place < line.len && shtext_byte(line, place) != mark) place++;
    return place < line.len && !stop_at_mark ? place + 1u : place;
}

static size_t behind_field(core_str_t line, uint64_t count, bool is_end, uint32_t mark) {
    size_t place = 0;
    for (uint64_t turn = 0; turn < count && place < line.len; turn++) {
        place = step_field(line, place, is_end && turn + 1u == count, mark);
    }
    return place;
}

core_str_t shtext_key_slice(core_str_t line, const shtext_key *key, bool has_sign, char sign) {
    uint32_t mark = has_sign ? (uint8_t)sign : SHTEXT_BYTES;
    size_t begin = behind_field(line, key->first - 1u, false, mark);
    size_t end = key->last != 0 ? behind_field(line, key->last, true, mark) : line.len;
    return end > begin ? shtext_part(line, begin, end) : (core_str_t){line.ptr + begin, 0};
}

static size_t read_digits(core_str_t text, size_t place) {
    while (place < text.len && shtext_is_digit(shtext_byte(text, place))) place++;
    return place;
}

static core_str_t read_whole(core_str_t text, size_t *place) {
    size_t begin = *place;
    *place = read_digits(text, *place);
    core_str_t whole = shtext_part(text, begin, *place);
    while (whole.len != 0 && whole.ptr[0] == '0') whole = shtext_behind(whole, 1);
    return whole;
}

static core_str_t read_part(core_str_t text, size_t *place) {
    if (*place >= text.len || text.ptr[*place] != '.') return (core_str_t){0};
    size_t begin = *place + 1u;
    *place = read_digits(text, begin);
    core_str_t part = shtext_part(text, begin, *place);
    while (part.len != 0 && part.ptr[part.len - 1u] == '0') part.len--;
    return part;
}

static shtext_number parse_number(core_str_t text) {
    shtext_number number = {0};
    size_t place = skip_blanks(text, 0);
    bool negative = place < text.len && text.ptr[place] == '-';
    if (negative) place++;
    number.whole = read_whole(text, &place);
    number.part = read_part(text, &place);
    number.unit = place < text.len ? shtext_byte(text, place) : 0;
    if (number.whole.len != 0 || number.part.len != 0) number.sign = negative ? -1 : 1;
    return number;
}

static int32_t unit_order(const shtext_number *number) {
    static const uint8_t units[] = "KMGTPEZYRQ";
    uint8_t byte = number->unit == 'k' ? 'K' : number->unit;
    if (number->sign == 0) return 0;
    for (int32_t index = 0; units[index] != 0; index++) {
        if (units[index] == byte) return number->sign * (index + 1);
    }
    return 0;
}

static int32_t compare_numbers(const shtext_number *left, const shtext_number *right) {
    if (left->sign != right->sign) return left->sign < right->sign ? -1 : 1;
    if (left->sign == 0) return 0;
    int32_t order = 0;
    if (left->whole.len != right->whole.len) order = left->whole.len < right->whole.len ? -1 : 1;
    else order = shtext_compare_bytes(left->whole, right->whole);
    if (order == 0) order = shtext_compare_bytes(left->part, right->part);
    return left->sign * order;
}

int32_t shtext_compare_key(core_str_t left, core_str_t right, const shtext_key *key) {
    if (!key->numeric && !key->human) return shtext_compare_bytes(left, right);
    shtext_number one = parse_number(left);
    shtext_number two = parse_number(right);
    int32_t order = 0;
    if (key->human) {
        int32_t left_unit = unit_order(&one);
        int32_t right_unit = unit_order(&two);
        order = left_unit < right_unit ? -1 : (left_unit > right_unit ? 1 : 0);
    }
    return order != 0 ? order : compare_numbers(&one, &two);
}

int32_t shtext_compare_lines(const shtext_run *run, core_str_t left, core_str_t right) {
    for (size_t index = 0; index < run->sorting.key_count; index++) {
        const shtext_key *key = &run->sorting.keys[index];
        core_str_t one = shtext_key_slice(left, key, run->has_sign, run->sign);
        core_str_t two = shtext_key_slice(right, key, run->has_sign, run->sign);
        int32_t order = shtext_compare_key(one, two, key);
        if (order != 0) return key->reverse ? -order : order;
    }
    if (shtext_has(run, SHTEXT_SORT_UNIQUE) && run->sorting.key_count != 0) return 0;
    int32_t order = shtext_compare_bytes(left, right);
    return shtext_has(run, SHTEXT_SORT_REVERSE) ? -order : order;
}
