#include "lib/view/screenweight/screenweight.h"
#include "lib/view/screenweight/src/weight_program.h"

typedef struct weight_reader {
    weight_program *program;
    core_str_t text;
    size_t place;
    uint32_t depth;
    bool plain;
    uint32_t opened[SCREENWEIGHT_DEPTH_MAX];
} weight_reader;

static bool reader_at(const weight_reader *reader, const char *sign) {
    core_str_t rest = {.ptr = reader->text.ptr + reader->place, .len = reader->text.len - reader->place};
    return core_str_starts_with(rest, core_str_from_cstr(sign));
}

static bool reader_is(const weight_reader *reader, const char *letters) {
    for (size_t index = 0; letters[index] != '\0'; index++) {
        if (reader->text.ptr[reader->place] == letters[index]) return true;
    }
    return false;
}

static bool reader_left(const weight_reader *reader) {
    return reader->place < reader->text.len;
}

static core_str_t reader_since(const weight_reader *reader, size_t start) {
    size_t end = reader_left(reader) ? reader->place : reader->text.len;
    return (core_str_t){.ptr = reader->text.ptr + start, .len = end - start};
}

static bool reader_open(weight_reader *reader) {
    if (reader->depth == SCREENWEIGHT_DEPTH_MAX) return false;
    reader->opened[reader->depth] = reader->program->held;
    reader->depth++;
    return true;
}

static void reader_quoted(weight_reader *reader) {
    char quote = reader->text.ptr[reader->place];
    reader->place++;
    size_t start = reader->place;
    while (reader_left(reader) && reader->text.ptr[reader->place] != quote) reader->place += reader_is(reader, "\\") ? sizeof "\\n" - 1 : 1;
    weight_say(reader->program, reader_since(reader, start));
    reader->place++;
}

static bool reader_digit(core_str_t word) {
    unsigned char first = (unsigned char)word.ptr[0];
    unsigned char second = word.len > 1 ? (unsigned char)word.ptr[1] : 0;
    bool sign = first == '-' || first == '+' || first == '.';
    return (first >= '0' && first <= '9') || (sign && ((second >= '0' && second <= '9') || second == '.'));
}

static bool reader_plain(core_str_t word) {
    return core_str_eq(word, core_str_from_cstr("true")) || core_str_eq(word, core_str_from_cstr("false")) || core_str_eq(word, core_str_from_cstr("null"));
}

static void reader_leaf(weight_reader *reader, core_str_t word) {
    if (reader_digit(word)) weight_number(reader->program);
    else if (reader_plain(word)) weight_step(reader->program);
    else weight_say(reader->program, word);
}

static bool reader_word(weight_reader *reader) {
    size_t start = reader->place;
    while (reader_left(reader) && !reader_is(reader, " \t\r\n,:(){}'\"$")) reader->place++;
    core_str_t word = reader_since(reader, start);
    while (reader_left(reader) && reader_is(reader, " \t\r\n")) reader->place++;
    if (word.len == 0) {
        reader->place++;
        weight_step(reader->program);
        return true;
    }
    if (reader_left(reader) && reader_is(reader, "(")) {
        reader->place++;
        weight_call_name(reader->program, word);
        return reader_open(reader);
    }
    reader_leaf(reader, word);
    if (reader_left(reader) && reader_is(reader, ":")) reader->place++;
    return true;
}

static bool reader_sign(weight_reader *reader) {
    if (reader_at(reader, "${")) {
        reader->place += sizeof "${" - 1;
        return reader_open(reader);
    }
    if (!reader_is(reader, ")}")) return reader_word(reader);
    reader->depth--;
    if (reader_is(reader, ")")) weight_call_end(reader->program, reader->opened[reader->depth]);
    else if (reader->program->held == reader->opened[reader->depth]) weight_step(reader->program);
    reader->place++;
    return true;
}

static bool reader_expression(weight_reader *reader) {
    reader->plain = false;
    reader->depth = 0;
    if (!reader_sign(reader)) return false;
    while (reader->depth > 0 && reader_left(reader)) {
        if (reader_is(reader, " \t\r\n,")) reader->place++;
        else if (reader_is(reader, "'\"")) reader_quoted(reader);
        else if (!reader_sign(reader)) return false;
    }
    return true;
}

static bool reader_part(weight_reader *reader) {
    size_t start = reader->place;
    if (reader_at(reader, "${")) return reader_expression(reader);
    if (reader_at(reader, "\\${")) {
        reader->place += sizeof "\\${" - 1;
        weight_say(reader->program, core_str_from_cstr("${"));
        return true;
    }
    while (reader_left(reader) && !reader_at(reader, "${") && !reader_at(reader, "\\${")) reader->place++;
    weight_say(reader->program, reader_since(reader, start));
    return true;
}

bool weight_template(weight_program *program, core_str_t text) {
    weight_reader reader = {.program = program, .text = text, .plain = true};
    uint32_t held = program->held;
    if (text.len == 0) weight_step(program);
    while (reader_left(&reader)) {
        if (!reader_part(&reader)) return false;
    }
    if (reader.plain && program->held == held + 1) return true;
    program->held = held;
    weight_step(program);
    return true;
}
