#include <string.h>

#include "apps/club/face/tests/say_kit_internal.h"
#include "lib/base/core/parse.h"
#include "lib/fmt/eutime/eutime.h"
#include "lib/fmt/jw/jw.h"

enum { SAY_DATE_BYTES = 10, SAY_MOMENT_BYTES = 16, SAY_SHORT_NAME = 3 };

typedef struct say_reader {
    core_str_t text;
    size_t place;
    json_writer_t *writer;
} say_reader;

static const char *const say_weekdays[] = {"Monday", "Tuesday", "Wednesday", "Thursday", "Friday", "Saturday", "Sunday"};
static const char *const say_months[] = {"January", "February", "March", "April", "May", "June",
                                         "July", "August", "September", "October", "November", "December"};
static const char say_word_letters[] = "abcdefghijklmnopqrstuvwxyzABCDEFGHIJKLMNOPQRSTUVWXYZ0123456789_/";

static bool say_one_of(char letter, const char *letters) {
    return letter != '\0' && strchr(letters, letter) != NULL;
}

static char say_letter(const say_reader *reader) {
    if (reader->place >= reader->text.len) return '\0';
    return reader->text.ptr[reader->place];
}

static void say_skip_spaces(say_reader *reader) {
    while (say_letter(reader) == ' ') reader->place++;
}

static bool say_step(say_reader *reader, char wanted) {
    say_skip_spaces(reader);
    if (say_letter(reader) != wanted) return false;
    reader->place++;
    return true;
}

static core_str_t say_word(say_reader *reader) {
    say_skip_spaces(reader);
    size_t start = reader->place;
    if (say_letter(reader) == '-') reader->place++;
    while (say_one_of(say_letter(reader), say_word_letters)) reader->place++;
    return (core_str_t){reader->text.ptr + start, reader->place - start};
}

static void say_quoted(say_reader *reader) {
    core_buf_t out = say_place();
    while (say_letter(reader) != '\'' && reader->place < reader->text.len) {
        if (say_letter(reader) == '\\') reader->place++;
        core_buf_put_char(&out, say_letter(reader));
        reader->place++;
    }
    reader->place++;
    json_w_string(reader->writer, core_buf_str(&out));
}

static void say_named(const say_reader *reader, const char *key, core_str_t name) {
    json_w_begin_object(reader->writer);
    json_w_key(reader->writer, core_str_from_cstr(key));
    json_w_string(reader->writer, name);
}

static bool say_worded(say_reader *reader, core_str_t name) {
    bool holds = core_str_eq(name, core_str_from_cstr("true"));
    if (name.len == 0) say_wrong("an expression that cannot be read");
    if (name.len > 0 && say_one_of(name.ptr[0], "-0123456789")) {
        json_w_number_text(reader->writer, name);
    } else if (holds || core_str_eq(name, core_str_from_cstr("false"))) {
        json_w_bool(reader->writer, holds);
    } else if (say_step(reader, '(')) {
        say_named(reader, "@call", name);
        json_w_key(reader->writer, core_str_from_cstr("args"));
        json_w_begin_object(reader->writer);
        return true;
    } else {
        say_named(reader, "@path", name);
        json_w_end_object(reader->writer);
    }
    return false;
}

static bool say_opens(say_reader *reader) {
    if (!say_step(reader, '\'')) return say_worded(reader, say_word(reader));
    say_quoted(reader);
    return false;
}

static bool say_keyed(say_reader *reader) {
    core_str_t take = say_word(reader);
    if (take.len == 0 || !say_step(reader, ':')) return false;
    json_w_key(reader->writer, take);
    return true;
}

static void say_expression(say_reader *reader) {
    uint32_t open = say_opens(reader) ? 1u : 0u;
    while (open > 0) {
        if (say_step(reader, ')')) {
            json_w_end_object(reader->writer);
            json_w_end_object(reader->writer);
            open--;
        } else if (!say_keyed(reader)) {
            say_wrong("a call that cannot be read");
            return;
        } else if (say_opens(reader)) {
            open++;
            continue;
        }
        if (open > 0 && say_step(reader, ',')) say_skip_spaces(reader);
    }
}

static size_t say_plain_end(core_str_t pattern, size_t start) {
    size_t place = start;
    while (place < pattern.len && (pattern.ptr[place] != '$' || place + 1u >= pattern.len || pattern.ptr[place + 1u] != '{')) place++;
    return place;
}

static size_t say_expression_end(core_str_t pattern, size_t start) {
    bool quoted = false;
    size_t place = start;
    while (place < pattern.len && (quoted || pattern.ptr[place] != '}')) {
        if (pattern.ptr[place] == '\'') quoted = !quoted;
        place++;
    }
    return place;
}

static size_t say_put_expression(json_writer_t *writer, core_str_t pattern, size_t start) {
    size_t close = say_expression_end(pattern, start);
    say_reader reader = {.text = {pattern.ptr + start, close - start}, .writer = writer};
    say_expression(&reader);
    if (reader.place != reader.text.len) say_wrong("an expression with a rest");
    return close + 1u;
}

const json_value_t *say_pieces(core_str_t pattern) {
    core_buf_t out = say_place();
    json_writer_t writer;
    size_t place = 0;
    json_w_start(&writer, &out);
    json_w_begin_array(&writer);
    while (place < pattern.len) {
        size_t end = say_plain_end(pattern, place);
        if (end > place) json_w_string(&writer, (core_str_t){pattern.ptr + place, end - place});
        place = end < pattern.len ? say_put_expression(&writer, pattern, end + 2u) : end;
    }
    json_w_end_array(&writer);
    const json_value_t *pieces = json_w_done(&writer) ? say_parsed(core_buf_str(&out)) : NULL;
    if (pieces == NULL) say_wrong("a pattern that cannot be read, or is too long");
    return pieces;
}

static uint64_t say_digits(core_str_t text, size_t place) {
    uint64_t number = 0;
    if (!core_parse_u64((core_str_t){text.ptr + place, 2}, &number)) say_wrong("a moment with something that is no digit");
    return number;
}

static void say_put_name(core_buf_t *out, const char *name, size_t letters) {
    core_buf_put(out, name, letters > SAY_SHORT_NAME ? strlen(name) : SAY_SHORT_NAME);
}

static void say_put_small(core_buf_t *out, uint64_t number, size_t letters) {
    if (letters > 1u && number < 10u) core_buf_put_char(out, '0');
    core_buf_put_u64(out, number);
}

static void say_put_clock(core_buf_t *out, core_str_t moment, char letter) {
    if (moment.len < SAY_MOMENT_BYTES) {
        say_wrong("a clock of a day");
        return;
    }
    core_buf_put(out, moment.ptr + (letter == 'H' ? 11 : 14), 2);
}

static void say_put_field(core_buf_t *out, core_str_t moment, char letter, size_t letters) {
    int32_t day = 0;
    uint64_t month = say_digits(moment, 5);
    if (!eutime_day_from_text((core_str_t){moment.ptr, SAY_DATE_BYTES}, &day)) say_wrong("a day that is none");
    if (letter == 'E') say_put_name(out, say_weekdays[(uint32_t)eutime_weekday(day) % 7u], letters);
    else if (letter == 'M' && letters > 2u) say_put_name(out, say_months[(month + 11u) % 12u], letters);
    else if (letter == 'M') say_put_small(out, month, letters);
    else if (letter == 'd') say_put_small(out, say_digits(moment, 8), letters);
    else if (letter == 'y') core_buf_put(out, moment.ptr, 4);
    else say_put_clock(out, moment, letter);
}

say_value say_date(say_value moment, core_str_t pattern) {
    core_buf_t out = say_place();
    size_t place = 0;
    if (moment.sort == SAY_NONE) return moment;
    if (moment.sort != SAY_TEXT || moment.text.len < SAY_DATE_BYTES) return say_broken("a moment that is none");
    while (place < pattern.len) {
        size_t letters = 1;
        char letter = pattern.ptr[place];
        while (place + letters < pattern.len && pattern.ptr[place + letters] == letter) letters++;
        if (letter != ' ' && strchr("EdMyHm", letter) != NULL) say_put_field(&out, moment.text, letter, letters);
        else core_buf_put(&out, pattern.ptr + place, letters);
        place += letters;
    }
    return say_text(core_buf_str(&out));
}
