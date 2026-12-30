#include <string.h>

#include "lib/base/core/units.h"
#include "lib/ds/shrun/src/shrun_internal.h"
#include "lib/fmt/jutf8/jutf8.h"

static uint8_t byte_at(const shrun_said *said, size_t place) {
    if (place < said->output.len) return (uint8_t)said->output.ptr[place];
    return (uint8_t)said->errors.ptr[place - said->output.len];
}

static size_t find_end(const shrun_said *said) {
    size_t limit = SHRUN_SIDE - SHRUN_NEAR;
    for (size_t place = SHRUN_SIDE; place >= limit; place--) {
        if (byte_at(said, place - 1u) == '\n') return place;
    }
    for (size_t step = 0; step < UTF8_MAX_LENGTH; step++) {
        size_t place = SHRUN_SIDE - step;
        if ((byte_at(said, place) & ~UTF8_CONTINUATION_MASK) != UTF8_CONTINUATION) return place;
    }
    return SHRUN_SIDE;
}

static size_t find_begin(const shrun_said *said, size_t total) {
    size_t start = total - SHRUN_SIDE;
    size_t limit = start + SHRUN_NEAR;
    for (size_t place = start; place < limit; place++) {
        if (byte_at(said, place) == '\n') return place + 1u;
    }
    for (size_t step = 0; step < UTF8_MAX_LENGTH; step++) {
        size_t place = start + step;
        if ((byte_at(said, place) & ~UTF8_CONTINUATION_MASK) != UTF8_CONTINUATION) return place;
    }
    return start;
}

static size_t count_lines(const shrun_said *said, size_t from, size_t end) {
    size_t lines = 0;
    for (size_t place = from; place < end; place++) {
        if (byte_at(said, place) == '\n') lines++;
    }
    return lines;
}

static void emit_slice(const shrun_said *said, shrun_text *into, size_t from, size_t end) {
    for (size_t place = from; place < end; place++) {
        if (into->length < into->most) {
            into->bytes[into->length] = (char)byte_at(said, place);
            into->length++;
        }
    }
}

static void emit_bytes(shrun_text *into, const char *text, size_t length) {
    size_t room = into->most - into->length;
    if (length > room) length = room;
    if (length != 0) memcpy(into->bytes + into->length, text, length);
    into->length += length;
}

static void emit_number(shrun_text *into, size_t value) {
    static const char table[] = "0123456789";
    char digits[SHRUN_DIGITS_ROOM];
    size_t count = 0;
    do {
        digits[count] = table[value % CORE_DECIMAL_BASE];
        count++;
        value /= CORE_DECIMAL_BASE;
    } while (value != 0);
    while (count > 0) {
        count--;
        emit_bytes(into, &digits[count], 1);
    }
}

static void emit_how(const shrun_said *said, shrun_text *into, size_t end, size_t left) {
    static const char tail_how[] = "to see them, put the line in ( ) and add: | tail -c +";
    static const char head_how[] = " | head -c ";
    static const char less_how[] = "to see more, ask for less at once";
    if (end + left <= said->output.len && said->errors.len == 0) {
        emit_bytes(into, tail_how, sizeof tail_how - 1u);
        emit_number(into, end + 1u);
        emit_bytes(into, head_how, sizeof head_how - 1u);
        emit_number(into, left);
    } else {
        emit_bytes(into, less_how, sizeof less_how - 1u);
    }
}

static void emit_mark(const shrun_said *said, shrun_text *into, size_t end, size_t begin) {
    static const char bytes_word[] = " bytes and ";
    static const char lines_word[] = " lines left out here; ";
    static const char end_word[] = "]\n";
    size_t left = begin - end;
    emit_bytes(into, "[", 1);
    emit_number(into, left);
    emit_bytes(into, bytes_word, sizeof bytes_word - 1u);
    emit_number(into, count_lines(said, end, begin));
    emit_bytes(into, lines_word, sizeof lines_word - 1u);
    emit_how(said, into, end, left);
    emit_bytes(into, end_word, sizeof end_word - 1u);
}

void shrun_show(const shrun_said *said, shrun_text *into) {
    size_t total = said->output.len + said->errors.len;
    size_t end = 0;
    size_t begin = 0;
    into->length = 0;
    if (total <= SHRUN_SHOWN) {
        emit_bytes(into, said->output.ptr, said->output.len);
        emit_bytes(into, said->errors.ptr, said->errors.len);
        return;
    }
    end = find_end(said);
    begin = find_begin(said, total);
    emit_slice(said, into, 0, end);
    if (end == 0 || byte_at(said, end - 1u) != '\n') emit_bytes(into, "\n", 1);
    emit_mark(said, into, end, begin);
    emit_slice(said, into, begin, total);
}
