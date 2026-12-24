#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>
#include <string.h>

#include "lib/fmt/jutf8/jutf8.h"
#include "systems/factory_work/run/brief/src/brief_text.h"

static const char text_digits[] = "0123456789";
static const char text_gap[] = ">\n";
static const char text_mark[] = "> ";
static const char text_newline[] = "\n";

void brief_put(brief_writer *writer, const char *bytes, size_t len) {
    if (writer->full) return;
    if (writer->text != NULL && len > writer->cap - writer->used) {
        writer->full = true;
        return;
    }
    if (writer->text != NULL && len > 0u) memcpy(writer->text + writer->used, bytes, len);
    writer->used += len;
}

void brief_put_text(brief_writer *writer, const char *text) {
    brief_put(writer, text, strlen(text));
}

static uint8_t byte_value(char byte) {
    return (unsigned char)byte;
}

static char clean_byte(char byte) {
    uint8_t value = byte_value(byte);
    if (byte == '\t') return byte;
    if (value < ' ' || value == BRIEF_DEL) return ' ';
    return byte;
}

static size_t put_character(brief_writer *writer, core_str_t text, size_t place) {
    const unsigned char *raw = (const unsigned char *)text.ptr;
    size_t size = json_utf8_seq_len(raw + place, text.len - place);
    if (size > 1u) {
        if (!json_utf8_hidden(raw + place, size) || json_utf8_in_emoji(raw, text.len, place)) brief_put(writer, text.ptr + place, size);
        return size;
    }
    char byte = clean_byte(text.ptr[place]);
    brief_put(writer, &byte, 1u);
    return 1;
}

void brief_put_clean(brief_writer *writer, const char *bytes, size_t len) {
    size_t index = 0;
    while (index < len) index += put_character(writer, (core_str_t){.ptr = bytes, .len = len}, index);
}

bool brief_shows(const char *bytes, size_t len) {
    size_t index = 0;
    while (index < len) {
        char one[BRIEF_CHARACTER_MAX];
        brief_writer writer = {one, 0, sizeof one, false};
        index += put_character(&writer, (core_str_t){.ptr = bytes, .len = len}, index);
        if (brief_trimmed(one, writer.used) > 0u) return true;
    }
    return false;
}

void brief_put_number(brief_writer *writer, uint64_t number) {
    char digits[BRIEF_DIGITS_MAX];
    size_t spot = BRIEF_DIGITS_MAX - 1u;
    digits[spot] = text_digits[number % BRIEF_RADIX];
    for (uint64_t rest = number / BRIEF_RADIX; rest > 0u; rest /= BRIEF_RADIX) {
        spot--;
        digits[spot] = text_digits[rest % BRIEF_RADIX];
    }
    brief_put(writer, digits + spot, BRIEF_DIGITS_MAX - spot);
}

static bool blank(char byte) {
    uint8_t value = byte_value(byte);
    return value <= ' ' || value == BRIEF_DEL;
}

size_t brief_trimmed(const char *bytes, size_t len) {
    size_t kept = len;
    while (kept > 0u && blank(bytes[kept - 1u])) kept--;
    return kept;
}

size_t brief_line_stop(const char *bytes, size_t len) {
    size_t index = 0;
    while (index < len && bytes[index] != '\n') index++;
    return index;
}

static void quote_line(brief_writer *writer, const char *line, size_t len) {
    size_t kept = brief_trimmed(line, len);
    if (kept == 0u) {
        brief_put_text(writer, text_gap);
        return;
    }
    brief_put_text(writer, text_mark);
    brief_put_clean(writer, line, kept);
    brief_put_text(writer, text_newline);
}

void brief_quote(brief_writer *writer, const char *bytes, size_t len) {
    size_t rest = brief_trimmed(bytes, len);
    size_t spot = 0;
    while (spot < rest) {
        size_t stop = brief_line_stop(bytes + spot, rest - spot);
        quote_line(writer, bytes + spot, stop);
        spot += stop + 1u;
    }
}
