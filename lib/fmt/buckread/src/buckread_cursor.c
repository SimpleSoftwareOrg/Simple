#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#include "lib/fmt/buckread/src/buckread_internal.h"

bool buckread_is_digit(char byte) {
    uint8_t code = (uint8_t)byte;
    return code >= '0' && code <= '9';
}

bool buckread_in_word(char byte) {
    uint8_t code = (uint8_t)byte;
    return (code >= 'a' && code <= 'z') || (code >= 'A' && code <= 'Z') || code == '_' || buckread_is_digit(byte);
}

bool buckread_is(core_str_t text, const char *word) {
    return core_str_eq(text, core_str_from_cstr(word));
}

bool buckread_refuse(buckread_reader *reader, buckread_code code, core_str_t word, uint32_t line) {
    reader->answer = (buckread_answer){.word = word, .line = line, .code = code};
    return false;
}

bool buckread_refuse_here(buckread_reader *reader) {
    return buckread_refuse(reader, BUCKREAD_NOT_OURS, buckread_here(reader), reader->line);
}

bool buckread_refuse_full(buckread_reader *reader) {
    return buckread_refuse(reader, BUCKREAD_FULL, (core_str_t){NULL, 0}, reader->line);
}

core_str_t buckread_here(const buckread_reader *reader) {
    size_t end = reader->cur;
    if (reader->cur == reader->stop) {
        return (core_str_t){NULL, 0};
    }
    while (end < reader->stop && buckread_in_word(reader->bytes[end])) {
        end++;
    }
    return (core_str_t){reader->bytes + reader->cur, end == reader->cur ? 1u : end - reader->cur};
}

void buckread_take(buckread_reader *reader) {
    if (reader->cur < reader->stop) {
        reader->line += reader->bytes[reader->cur] == '\n' ? 1u : 0u;
        reader->cur++;
    }
}

static void skip_comment(buckread_reader *reader) {
    while (reader->cur < reader->stop && reader->bytes[reader->cur] != '\n') {
        reader->cur++;
    }
}

static bool is_blank(const buckread_reader *reader) {
    char byte = reader->bytes[reader->cur];
    return byte == ' ' || byte == '#' || (byte == '\n' && reader->depth > 0u);
}

static void skip_blanks(buckread_reader *reader) {
    while (reader->cur < reader->stop && is_blank(reader)) {
        if (reader->bytes[reader->cur] == '#') {
            skip_comment(reader);
        } else {
            buckread_take(reader);
        }
    }
}

char buckread_sign(buckread_reader *reader) {
    skip_blanks(reader);
    if (reader->cur < reader->stop) return reader->bytes[reader->cur];
    return '\0';
}

uint32_t buckread_line(buckread_reader *reader) {
    skip_blanks(reader);
    return reader->line;
}

bool buckread_expect(buckread_reader *reader, char sign) {
    if (buckread_sign(reader) != sign) {
        return buckread_refuse_here(reader);
    }
    buckread_take(reader);
    return true;
}

bool buckread_open(buckread_reader *reader, char sign) {
    if (!buckread_expect(reader, sign)) {
        return false;
    }
    reader->depth++;
    return true;
}

bool buckread_goes_on(buckread_reader *reader, char close, uint32_t index) {
    if (buckread_sign(reader) != close && index > 0u && !buckread_expect(reader, ',')) {
        return false;
    }
    if (buckread_sign(reader) != close) {
        return true;
    }
    buckread_take(reader);
    reader->depth--;
    return false;
}

bool buckread_word(buckread_reader *reader, core_str_t *word) {
    char sign = buckread_sign(reader);
    if (!buckread_in_word(sign) || buckread_is_digit(sign)) {
        return buckread_refuse_here(reader);
    }
    *word = buckread_here(reader);
    reader->cur += word->len;
    return true;
}

static bool in_string(char byte) {
    return byte != '"' && byte != '\\' && byte != '\n' && byte != '\0';
}

bool buckread_string(buckread_reader *reader, core_str_t *text) {
    size_t end;
    if (buckread_sign(reader) != '"') {
        return buckread_refuse_here(reader);
    }
    end = reader->cur + 1u;
    while (end < reader->stop && in_string(reader->bytes[end])) {
        end++;
    }
    if (end == reader->stop || reader->bytes[end] != '"') {
        return buckread_refuse_here(reader);
    }
    *text = (core_str_t){reader->bytes + reader->cur + 1u, end - reader->cur - 1u};
    reader->cur = end + 1u;
    return true;
}
