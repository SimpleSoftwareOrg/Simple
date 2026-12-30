#include <stdbool.h>
#include <stddef.h>
#include <string.h>

#include "systems/outside/shared/outside_steady/src/outside_steady_internal.h"

enum { STEADY_RUN_MAX = 32 };

static bool is_digit(unsigned char byte) {
    return byte >= '0' && byte <= '9';
}

static bool is_letter(unsigned char byte) {
    return (byte >= 'a' && byte <= 'z') || (byte >= 'A' && byte <= 'Z');
}

static bool next_is(const steady_reader *reader, unsigned char byte) {
    return !reader->broken && reader->place < reader->len && reader->bytes[reader->place] == byte;
}

static bool skip(steady_reader *reader, unsigned char byte) {
    bool found = next_is(reader, byte);
    if (found) reader->place++;
    return found;
}

static void pass_minus(steady_reader *reader) {
    if (next_is(reader, '-')) reader->place++;
}

static void pass_sign(steady_reader *reader) {
    if (next_is(reader, '-') || next_is(reader, '+')) reader->place++;
}

void steady_text(steady_reader *reader, const char *text) {
    size_t len = strlen(text);
    if (reader->broken || reader->len - reader->place < len || memcmp(&reader->bytes[reader->place], text, len) != 0) {
        reader->broken = true;
        return;
    }
    reader->place += len;
}

void steady_word(steady_reader *reader) {
    size_t from = reader->place;
    while (!reader->broken && reader->place < reader->len) {
        unsigned char byte = reader->bytes[reader->place];
        if (!is_digit(byte) && !is_letter(byte) && byte != '-' && byte != '_' && byte != '.') break;
        reader->place++;
    }
    if (reader->place == from || reader->place - from > STEADY_RUN_MAX) reader->broken = true;
}

void steady_pass_digits(steady_reader *reader) {
    size_t from = reader->place;
    while (!reader->broken && reader->place < reader->len && is_digit(reader->bytes[reader->place])) reader->place++;
    if (reader->place == from || reader->place - from > STEADY_RUN_MAX) reader->broken = true;
}

steady_span steady_digits(steady_reader *reader) {
    steady_span run = {.from = reader->place, .len = 0};
    steady_pass_digits(reader);
    run.len = reader->place - run.from;
    return run;
}

steady_span steady_number(steady_reader *reader) {
    steady_span number = {.from = reader->place, .len = 0};
    steady_span whole;
    pass_minus(reader);
    whole = steady_digits(reader);
    if (!reader->broken && whole.len > 1 && reader->bytes[whole.from] == '0') reader->broken = true;
    if (skip(reader, '.')) steady_pass_digits(reader);
    if (skip(reader, 'e') || skip(reader, 'E')) {
        pass_sign(reader);
        steady_pass_digits(reader);
    }
    number.len = reader->place - number.from;
    return number;
}

bool steady_ended(const steady_reader *reader) {
    return !reader->broken && reader->place == reader->len;
}

size_t steady_zero(unsigned char *bytes, size_t len, steady_span value) {
    size_t rest = value.from + value.len;
    bytes[value.from] = '0';
    memmove(&bytes[value.from + 1u], &bytes[rest], len - rest);
    return len - value.len + 1u;
}
