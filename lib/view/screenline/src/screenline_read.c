#include <stddef.h>

#include "lib/base/core/parse.h"
#include "lib/view/screenline/src/screenline_internal.h"

static bool sline_take_name(core_str_t *rest, core_str_t *name) {
    core_str_t word = {NULL, 0};
    if (!screenline_take_word(rest, &word) || !screenline_is_name(word)) return false;
    *name = word;
    return true;
}

static bool sline_take_value(core_str_t *rest, core_str_t *value) {
    core_str_t word = {NULL, 0};
    if (!screenline_take_word(rest, &word) || !screenline_is_value(word)) return false;
    *value = word;
    return true;
}

static bool is_dot(core_str_t word) {
    return core_str_eq(word, core_str_from_cstr("."));
}

static bool sline_take_place(core_str_t *rest, screenline *line) {
    core_str_t word = {NULL, 0};
    core_str_t target = {NULL, 0};
    if (!screenline_take_word(rest, &word) || !screenline_take_word(rest, &target)) return false;
    if (core_str_eq(word, core_str_from_cstr("top"))) line->side = SCREENLINE_TOP;
    if (core_str_eq(word, core_str_from_cstr("bottom"))) line->side = SCREENLINE_BOTTOM;
    if (line->side == SCREENLINE_NOWHERE || (!is_dot(target) && !screenline_is_name(target))) return false;
    line->target = target;
    return true;
}

static bool read_move(core_str_t *rest, screenline *line) {
    return sline_take_name(rest, &line->name) && sline_take_place(rest, line);
}

static bool read_add(core_str_t *rest, screenline *line) {
    if (!sline_take_name(rest, &line->name)) return false;
    return rest->len == 0 || sline_take_place(rest, line);
}

static bool read_close(core_str_t *rest, screenline *line) {
    return sline_take_name(rest, &line->name);
}

static bool sline_read_set(core_str_t *rest, screenline *line) {
    core_str_t first = {NULL, 0};
    if (!screenline_take_word(rest, &first) || (!is_dot(first) && !screenline_is_name(first))) return false;
    line->name = first;
    if (!sline_take_name(rest, &line->key) || !sline_take_value(rest, &line->value)) return false;
    if (!is_dot(first)) return true;
    return core_str_eq(line->key, core_str_from_cstr("order")) && core_str_eq(line->value, core_str_from_cstr("standard"));
}

static bool is_width(core_str_t word) {
    static const char *const widths[] = {"full", "half", "third", "standard"};
    for (size_t index = 0; index < sizeof widths / sizeof widths[0]; index++) {
        if (core_str_eq(word, core_str_from_cstr(widths[index]))) return true;
    }
    return false;
}

static bool sline_read_size(core_str_t *rest, screenline *line) {
    return sline_take_name(rest, &line->name) && sline_take_value(rest, &line->value) && is_width(line->value);
}

static bool read_alone(core_str_t *rest, screenline *line) {
    (void)rest;
    (void)line;
    return true;
}

static bool read_count(core_str_t *rest, screenline *line) {
    core_str_t word = {NULL, 0};
    return screenline_take_word(rest, &word) && screenline_is_count(word, &line->number);
}

static bool sline_read_from(core_str_t *rest, screenline *line) {
    core_str_t word = {NULL, 0};
    if (!screenline_take_word(rest, &word) || !screenline_is_source(word)) return false;
    line->name = word;
    return true;
}

static bool sline_read_with(core_str_t *rest, screenline *line) {
    return sline_take_name(rest, &line->key) && sline_take_value(rest, &line->value);
}

static bool read_columns(core_str_t *rest, screenline *line) {
    core_str_t column = {NULL, 0};
    line->words = *rest;
    do {
        if (!sline_take_name(rest, &column)) return false;
    } while (rest->len > 0);
    return true;
}

static bool read_sort(core_str_t *rest, screenline *line) {
    if (!sline_take_name(rest, &line->key) || !sline_take_value(rest, &line->value)) return false;
    return core_str_eq(line->value, core_str_from_cstr("up")) || core_str_eq(line->value, core_str_from_cstr("down"));
}

static bool sline_read_only(core_str_t *rest, screenline *line) {
    core_str_t word = {NULL, 0};
    if (!sline_take_name(rest, &line->key)) return false;
    line->value = *rest;
    if (line->value.len > SCREENLINE_VALUE_MAX) return false;
    do {
        if (!sline_take_value(rest, &word)) return false;
    } while (rest->len > 0);
    return true;
}

typedef bool (*word_reader)(core_str_t *rest, screenline *line);

static const word_reader readers[] = {
    [SCREENLINE_MOVE] = read_move,
    [SCREENLINE_ADD] = read_add,
    [SCREENLINE_CLOSE] = read_close,
    [SCREENLINE_SET] = sline_read_set,
    [SCREENLINE_SIZE] = sline_read_size,
    [SCREENLINE_DROP] = read_alone,
    [SCREENLINE_UNDO] = read_alone,
    [SCREENLINE_STANDARD] = read_alone,
    [SCREENLINE_ADOPT] = read_count,
    [SCREENLINE_FROM] = sline_read_from,
    [SCREENLINE_WITH] = sline_read_with,
    [SCREENLINE_COLUMNS] = read_columns,
    [SCREENLINE_ROWS] = read_count,
    [SCREENLINE_SORT] = read_sort,
    [SCREENLINE_ONLY] = sline_read_only,
};

static bool spaced_well(core_str_t text) {
    if (text.len == 0 || text.ptr[0] == ' ' || text.ptr[text.len - 1] == ' ') return false;
    for (size_t index = 0; index < text.len; index++) {
        unsigned char byte = (unsigned char)text.ptr[index];
        if (core_ascii_control(byte)) return false;
    }
    return core_str_find(text, core_str_from_cstr("  ")) == CORE_NPOS;
}

static uint16_t read_rest(core_str_t rest, screenline *line) {
    if (line->word == SCREENLINE_NEW && !sline_take_name(&rest, &line->name)) return SCREENREASON_FORM;
    if (line->word == SCREENLINE_NEW || line->word == SCREENLINE_TITLE) {
        line->words = rest;
        return rest.len == 0 ? SCREENREASON_FORM : screenline_title(rest);
    }
    if (!readers[line->word](&rest, line) || rest.len != 0) return SCREENREASON_FORM;
    return SCREENREASON_NONE;
}

static bool sline_word_shows(core_str_t word) {
    for (size_t index = 0; index < word.len; index++) {
        unsigned char byte = (unsigned char)word.ptr[index];
        if (byte <= ' ' || byte > '~') return false;
    }
    return true;
}

static uint16_t sline_read_form(const screenline_limits *limits, core_str_t text, screenline *line) {
    core_str_t rest = text;
    core_str_t first = {NULL, 0};
    if (text.len > limits->line_max || !spaced_well(text) || !screenline_take_word(&rest, &first)) return SCREENREASON_FORM;
    if (limits->lines_max == 0 || limits->text_max == 0) return SCREENREASON_COUNT;
    if (screenline_word_later(first)) return SCREENREASON_LATER;
    if (!screenline_word_find(first, &line->word)) {
        if (sline_word_shows(first)) line->words = first;
        return SCREENREASON_WORD;
    }
    return read_rest(rest, line);
}

uint16_t screenline_read(const screenline_limits *limits, core_str_t text, screenline *line) {
    screenline found = {0};
    uint16_t reason = sline_read_form(limits, text, &found);
    if (reason == SCREENREASON_WORD) {
        *line = (screenline){.words = found.words};
        return reason;
    }
    *line = reason == SCREENREASON_NONE ? found : (screenline){0};
    return reason;
}

bool screenline_next(core_str_t *rest, core_str_t *line) {
    core_str_t tail = {NULL, 0};
    if (rest->ptr == NULL) return false;
    if (core_str_split_once(*rest, core_str_from_cstr("\n"), line, &tail)) {
        rest->ptr += line->len + 1;
        rest->len = tail.len;
        return true;
    }
    *line = *rest;
    *rest = (core_str_t){NULL, 0};
    return true;
}
