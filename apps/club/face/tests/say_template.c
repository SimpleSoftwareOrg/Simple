#include <string.h>

#include "apps/club/face/tests/say_kit_internal.h"
#include "lib/fmt/eutime/eutime.h"
#include "lib/fmt/jw/jw.h"

enum { SAY_DATE_BYTES = 10, SAY_MOMENT_BYTES = 16, SAY_SHORT_NAME = 3 };

typedef struct say_reader {
    core_str_t text;
    size_t place;
    json_writer_t writer;
} say_reader;

static const char *const say_weekdays[] = {"Monday", "Tuesday", "Wednesday", "Thursday", "Friday", "Saturday", "Sunday"};
static const char *const say_months[] = {"January", "February", "March", "April", "May", "June",
                                         "July", "August", "September", "October", "November", "December"};

static char say_letter(const say_reader *reader) {
    return reader->place < reader->text.len ? reader->text.ptr[reader->place] : '\0';
}

static bool say_word_letter(char letter) {
    return (letter >= 'a' && letter <= 'z') || (letter >= 'A' && letter <= 'Z') || (letter >= '0' && letter <= '9') || letter == '_' || letter == '/';
}

static bool say_step(say_reader *reader, char wanted) {
    while (say_letter(reader) == ' ') reader->place++;
    if (say_letter(reader) != wanted) return false;
    reader->place++;
    return true;
}

static core_str_t say_word(say_reader *reader) {
    while (say_letter(reader) == ' ') reader->place++;
    size_t start = reader->place;
    while (say_word_letter(say_letter(reader))) reader->place++;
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
    json_w_string(&reader->writer, core_buf_str(&out));
}

static void say_expression(say_reader *reader);

static void say_named(say_reader *reader, const char *key, core_str_t name) {
    json_w_begin_object(&reader->writer);
    json_w_key(&reader->writer, core_str_from_cstr(key));
    json_w_string(&reader->writer, name);
}

static void say_called(say_reader *reader, core_str_t name) {
    say_named(reader, "@call", name);
    json_w_key(&reader->writer, core_str_from_cstr("args"));
    json_w_begin_object(&reader->writer);
    while (!say_step(reader, ')')) {
        core_str_t take = say_word(reader);
        if (take.len == 0 || !say_step(reader, ':')) {
            (void)say_broken("a call that cannot be read");
            break;
        }
        json_w_key(&reader->writer, take);
        say_expression(reader);
        (void)say_step(reader, ',');
    }
    json_w_end_object(&reader->writer);
}

static void say_expression(say_reader *reader) {
    if (say_step(reader, '\'')) {
        say_quoted(reader);
        return;
    }
    core_str_t name = say_word(reader);
    if (name.len > 0 && name.ptr[0] >= '0' && name.ptr[0] <= '9') {
        json_w_number_text(&reader->writer, name);
        return;
    }
    if (core_str_eq(name, core_str_from_cstr("true")) || core_str_eq(name, core_str_from_cstr("false"))) {
        json_w_bool(&reader->writer, name.ptr[0] == 't');
        return;
    }
    if (name.len == 0) (void)say_broken("an expression that cannot be read");
    if (say_step(reader, '(')) say_called(reader, name);
    else say_named(reader, "@path", name);
    json_w_end_object(&reader->writer);
}

static say_value say_inline(core_str_t text, const say_row *scene) {
    say_reader reader = {.text = text};
    core_buf_t out = say_place();
    if (!json_w_init(&reader.writer, &out)) return say_broken("no writer");
    say_expression(&reader);
    if (reader.place != text.len || !json_w_done(&reader.writer)) return say_broken("an expression with a rest");
    return say_compute(say_parsed(core_buf_str(&out)), scene);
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

static void say_put(core_buf_t *out, say_value value) {
    if (value.sort != SAY_TEXT && value.sort != SAY_NONE) (void)say_broken("a pattern with something that is no text");
    core_buf_put_str(out, value.text);
}

say_value say_template(core_str_t pattern, const say_row *scene) {
    core_buf_t out = say_place();
    size_t place = 0;
    while (place < pattern.len) {
        if (pattern.ptr[place] != '$' || place + 1u >= pattern.len || pattern.ptr[place + 1u] != '{') {
            core_buf_put_char(&out, pattern.ptr[place]);
            place++;
            continue;
        }
        size_t end = say_expression_end(pattern, place + 2u);
        say_put(&out, say_inline((core_str_t){pattern.ptr + place + 2u, end - place - 2u}, scene));
        place = end + 1u;
    }
    if (core_buf_overflow(&out)) return say_broken("a text that is too long");
    return say_text(core_buf_str(&out));
}

static uint32_t say_digits(core_str_t text, size_t place) {
    return (uint32_t)(text.ptr[place] - '0') * 10u + (uint32_t)(text.ptr[place + 1u] - '0');
}

static void say_put_name(core_buf_t *out, const char *name, size_t letters) {
    core_buf_put(out, name, letters > SAY_SHORT_NAME ? strlen(name) : SAY_SHORT_NAME);
}

static void say_put_small(core_buf_t *out, uint32_t number, size_t letters) {
    if (letters > 1u && number < 10u) core_buf_put_char(out, '0');
    core_buf_put_u64(out, number);
}

static void say_put_clock(core_buf_t *out, core_str_t moment, char letter) {
    if (moment.len < SAY_MOMENT_BYTES) {
        (void)say_broken("a clock of a day");
        return;
    }
    core_buf_put(out, moment.ptr + (letter == 'H' ? 11 : 14), 2);
}

static void say_put_field(core_buf_t *out, core_str_t moment, char letter, size_t letters) {
    int32_t day = 0;
    uint32_t month = say_digits(moment, 5);
    if (!eutime_day_from_text((core_str_t){moment.ptr, SAY_DATE_BYTES}, &day)) (void)say_broken("a day that is none");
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
