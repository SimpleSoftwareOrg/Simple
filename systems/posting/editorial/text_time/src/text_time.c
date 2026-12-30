#include "systems/posting/editorial/text_time/text_time.h"

#include <string.h>

enum {
    TEXT_TIME_BASE = 10,
    TEXT_TIME_PAIR = 2,
    TEXT_TIME_YEAR = 4,
    TEXT_TIME_MONTHS = 12
};

typedef struct text_time_number {
    size_t next;
    uint32_t value;
    uint32_t width;
} text_time_number;

typedef struct text_time_pair {
    size_t next;
    text_time_number left;
    text_time_number right;
    unsigned char mark;
} text_time_pair;

static unsigned char byte_at(core_str_t text, size_t offset) {
    unsigned char byte = 0;
    if (offset < text.len) memcpy(&byte, text.ptr + offset, sizeof byte);
    return byte;
}

static bool is_digit(unsigned char byte) {
    return byte >= '0' && byte <= '9';
}

static bool is_mark(unsigned char byte) {
    return byte == ':' || byte == '.';
}

static text_time_number read_number(core_str_t text, size_t offset, uint32_t most) {
    text_time_number number = {.next = offset};
    while (number.width < most && is_digit(byte_at(text, number.next))) {
        number.value = number.value * TEXT_TIME_BASE + byte_at(text, number.next) - (uint32_t)'0';
        number.next += 1u;
        number.width += 1u;
    }
    return number;
}

static bool starts_alone(core_str_t text, size_t offset) {
    size_t before = 0u;
    if (offset == 0) return true;
    before = offset - 1u;
    if (is_digit(byte_at(text, before))) return false;
    return !is_mark(byte_at(text, before)) || before == 0u || !is_digit(byte_at(text, before - 1u));
}

static bool ends_alone(core_str_t text, size_t offset) {
    if (is_digit(byte_at(text, offset))) return false;
    return !is_mark(byte_at(text, offset)) || !is_digit(byte_at(text, offset + 1u));
}

static bool read_pair(core_str_t text, size_t offset, text_time_pair *pair) {
    if (!is_digit(byte_at(text, offset)) || !starts_alone(text, offset)) return false;
    pair->left = read_number(text, offset, TEXT_TIME_PAIR);
    pair->mark = byte_at(text, pair->left.next);
    if (!is_mark(pair->mark)) return false;
    pair->right = read_number(text, pair->left.next + 1u, TEXT_TIME_PAIR);
    pair->next = pair->right.next;
    return pair->right.width > 0;
}

static bool hour_word_follows(core_str_t text, size_t offset) {
    size_t next = byte_at(text, offset) == ' ' ? offset + 1u : offset;
    if (next >= text.len) return false;
    return text.ptr[next] == 'h' || core_str_starts_with((core_str_t){text.ptr + next, text.len - next}, core_str_from_cstr("\xD1\x87"));
}

static bool is_old_clock(core_str_t text, const text_time_pair *pair, const post_local_date *old_date) {
    if (pair->right.width != TEXT_TIME_PAIR || !ends_alone(text, pair->next)) return false;
    if (pair->left.value != old_date->hour || pair->right.value != old_date->minute) return false;
    return pair->mark == ':' || hour_word_follows(text, pair->next);
}

static bool is_old_day(const text_time_pair *pair, const post_local_date *old_date) {
    if (pair->mark != '.' || pair->right.value > TEXT_TIME_MONTHS) return false;
    return pair->left.value == old_date->day && pair->right.value == old_date->month;
}

static void put_byte(text_time_out *out, char byte) {
    if (out->used >= out->cap) {
        out->overflow = true;
        return;
    }
    out->text[out->used] = byte;
    out->used += 1u;
}

static void put_number(text_time_out *out, uint32_t value, uint32_t width) {
    static const char digits_of[] = "0123456789";
    uint32_t left = value;
    uint32_t scale = 1u;
    for (uint32_t digits = 1u; digits < width || value / scale >= TEXT_TIME_BASE; digits++) scale *= TEXT_TIME_BASE;
    for (; scale > 0; scale /= TEXT_TIME_BASE) {
        put_byte(out, digits_of[left / scale % TEXT_TIME_BASE]);
        left %= scale;
    }
}

static size_t put_clock(core_str_t text, size_t offset, const text_time_move *move, text_time_out *out) {
    text_time_pair pair;
    if (!text_time_new_clock(move) || !read_pair(text, offset, &pair)) return 0;
    if (!is_old_clock(text, &pair, &move->before)) return 0;
    put_number(out, move->after.hour, pair.left.width);
    put_byte(out, pair.mark == ':' ? ':' : '.');
    put_number(out, move->after.minute, TEXT_TIME_PAIR);
    out->clocks += 1u;
    return pair.next - offset;
}

static size_t put_day(core_str_t text, size_t offset, const text_time_move *move, text_time_out *out) {
    text_time_pair pair;
    text_time_number year;
    if (!text_time_new_day(move) || !read_pair(text, offset, &pair) || !is_old_day(&pair, &move->before)) return 0;
    year = read_number(text, pair.next + 1u, TEXT_TIME_YEAR);
    if (byte_at(text, pair.next) != '.' || year.value != move->before.year) year = (text_time_number){.next = pair.next};
    if (!ends_alone(text, year.next)) return 0;
    put_number(out, move->after.day, pair.left.width);
    put_byte(out, '.');
    put_number(out, move->after.month, pair.right.width);
    if (year.width > 0) {
        put_byte(out, '.');
        put_number(out, move->after.year, TEXT_TIME_YEAR);
    }
    out->dates += 1u;
    return year.next - offset;
}

bool text_time_new_day(const text_time_move *move) {
    return move->before.day != move->after.day || move->before.month != move->after.month || move->before.year != move->after.year;
}

bool text_time_new_clock(const text_time_move *move) {
    return move->before.hour != move->after.hour || move->before.minute != move->after.minute;
}

bool text_time_apply(core_str_t text, const text_time_move *move, text_time_out *out) {
    size_t offset = 0;
    out->used = 0;
    out->clocks = 0;
    out->dates = 0;
    out->overflow = false;
    while (offset < text.len && !out->overflow) {
        size_t taken = put_day(text, offset, move, out);
        if (taken == 0) taken = put_clock(text, offset, move, out);
        if (taken == 0) {
            put_byte(out, text.ptr[offset]);
            taken = 1u;
        }
        offset += taken;
    }
    return !out->overflow && out->clocks + out->dates > 0;
}
