#include <string.h>

#include "lib/fmt/relplan/src/relplan_internal.h"

static bool next_word(relplan_cursor *cursor, core_str_t *line, core_str_t *word) {
    if (line->len == 0u) {
        return relplan_refuse(cursor, RELPLAN_MISSING, (core_str_t){0});
    }
    (void)core_str_split_once(*line, core_str_from_cstr(" "), word, line);
    if (word->len == 0u) {
        return relplan_refuse(cursor, RELPLAN_BAD_SPACE, (core_str_t){0});
    }
    return true;
}

static uint32_t wait_unit(char letter) {
    if (letter == 'm') {
        return RELPLAN_MINUTE_S;
    }
    if (letter == 'h') {
        return RELPLAN_HOUR_S;
    }
    return letter == 'd' ? RELPLAN_DAY_S : 0u;
}

static bool read_wait(relplan_cursor *cursor, core_str_t *line, core_str_t word, relplan_step *step) {
    core_str_t time;
    uint32_t size = 0;
    if (step->wait_s != 0u) {
        return relplan_refuse(cursor, RELPLAN_TWICE, word);
    }
    if (!next_word(cursor, line, &time)) {
        return false;
    }
    uint32_t unit = wait_unit(time.ptr[time.len - 1u]);
    core_str_t digits = {time.ptr, time.len - 1u};
    if (unit == 0u || !relplan_whole(digits, 1u, RELPLAN_WAIT_MOST_S / unit, &size)) {
        return relplan_refuse(cursor, RELPLAN_BAD_NUMBER, time);
    }
    step->wait_s = size * unit;
    return true;
}

static bool read_answers(relplan_cursor *cursor, core_str_t *line, core_str_t word, relplan_step *step) {
    core_str_t count;
    if (step->answers != 0u) {
        return relplan_refuse(cursor, RELPLAN_TWICE, word);
    }
    if (!next_word(cursor, line, &count)) {
        return false;
    }
    if (!relplan_whole(count, 1u, UINT32_MAX, &step->answers)) {
        return relplan_refuse(cursor, RELPLAN_BAD_NUMBER, count);
    }
    return true;
}

static bool has_figure(const relplan_step *step, core_str_t name) {
    for (uint32_t place = 0; place < step->figure_count; place++) {
        if (core_str_eq(step->figures[place].name, name)) {
            return true;
        }
    }
    return false;
}

static bool read_figure(relplan_cursor *cursor, core_str_t word, core_str_t name, relplan_step *step) {
    if (!step->good) {
        return relplan_refuse(cursor, RELPLAN_OUT_OF_PLACE, word);
    }
    if (step->figure_count == RELPLAN_FIGURES) {
        return relplan_refuse(cursor, RELPLAN_TOO_MANY, word);
    }
    if (!relplan_name_ok(name, RELPLAN_FIGURE_BYTES, true)) {
        return relplan_refuse(cursor, RELPLAN_BAD_NAME, word);
    }
    if (has_figure(step, name)) {
        return relplan_refuse(cursor, RELPLAN_TWICE, word);
    }
    step->figures[step->figure_count] = (relplan_figure){.name = name};
    step->figure_count++;
    return true;
}

static bool read_figure_value(relplan_cursor *cursor, core_str_t word, core_str_t key, relplan_step *step) {
    core_str_t value;
    (void)core_str_split_once(word, core_str_from_cstr("="), NULL, &value);
    if (step->figure_count == 0u) {
        return relplan_refuse(cursor, RELPLAN_OUT_OF_PLACE, word);
    }
    relplan_figure *figure = &step->figures[step->figure_count - 1u];
    bool is_max = relplan_same(key, "max");
    uint32_t *slot = is_max ? &figure->most : &figure->cases;
    if (*slot != 0u) {
        return relplan_refuse(cursor, RELPLAN_TWICE, word);
    }
    bool fine = is_max ? relplan_hundredths(value, RELPLAN_MAX_LEAST, RELPLAN_MAX_MOST, slot)
                       : relplan_whole(value, RELPLAN_CASES_LEAST, RELPLAN_CASES_MOST, slot);
    return fine ? true : relplan_refuse(cursor, RELPLAN_BAD_NUMBER, word);
}

static bool read_pair(relplan_cursor *cursor, core_str_t word, relplan_step *step) {
    core_str_t key;
    core_str_t value;
    (void)core_str_split_once(word, core_str_from_cstr("="), &key, &value);
    if (relplan_same(key, "errors")) {
        return read_figure(cursor, word, value, step);
    }
    if (relplan_same(key, "max") || relplan_same(key, "cases")) {
        return read_figure_value(cursor, word, key, step);
    }
    return relplan_refuse(cursor, RELPLAN_UNKNOWN_WORD, word);
}

static bool read_flag(relplan_cursor *cursor, core_str_t word, bool *flag) {
    if (*flag) {
        return relplan_refuse(cursor, RELPLAN_TWICE, word);
    }
    *flag = true;
    return true;
}

static bool read_simple_condition(relplan_cursor *cursor, core_str_t *line, core_str_t word, relplan_step *step) {
    if (relplan_same(word, "wait")) {
        return read_wait(cursor, line, word, step);
    }
    if (relplan_same(word, "answers")) {
        return read_answers(cursor, line, word, step);
    }
    if (relplan_same(word, "good")) {
        return read_flag(cursor, word, &step->good);
    }
    if (relplan_same(word, "yes")) {
        return read_flag(cursor, word, &step->yes);
    }
    return relplan_refuse(cursor, RELPLAN_UNKNOWN_WORD, word);
}

static bool read_condition(relplan_cursor *cursor, core_str_t *line, relplan_step *step) {
    core_str_t word;
    if (!next_word(cursor, line, &word)) {
        return false;
    }
    if (core_str_split_once(word, core_str_from_cstr("="), NULL, NULL)) {
        return read_pair(cursor, word, step);
    }
    return read_simple_condition(cursor, line, word, step);
}

static bool read_property(relplan_cursor *cursor, core_str_t word, relplan_step *step) {
    core_str_t name;
    core_str_t value;
    if (!core_str_split_once(word, core_str_from_cstr("="), &name, &value) ||
        !relplan_name_ok(name, RELPLAN_NAME_BYTES, false)) {
        return relplan_refuse(cursor, RELPLAN_BAD_NAME, word);
    }
    if (!relplan_whole(value, 1u, UINT32_MAX, &step->value)) {
        return relplan_refuse(cursor, RELPLAN_BAD_NUMBER, word);
    }
    step->property = name;
    return true;
}

static bool read_share(relplan_cursor *cursor, core_str_t *line, relplan_step *step) {
    core_str_t word;
    if (!next_word(cursor, line, &word)) {
        return false;
    }
    if (word.ptr[word.len - 1u] == '%') {
        core_str_t digits = {word.ptr, word.len - 1u};
        return relplan_hundredths(digits, 1u, RELPLAN_PARTS_MOST, &step->parts)
                   ? true
                   : relplan_refuse(cursor, RELPLAN_BAD_NUMBER, word);
    }
    return read_property(cursor, word, step);
}

static void fill_figure_defaults(relplan_step *step) {
    for (uint32_t place = 0; place < step->figure_count; place++) {
        relplan_figure *figure = &step->figures[place];
        if (figure->most == 0u) {
            figure->most = RELPLAN_MAX_USUAL;
        }
        if (figure->cases == 0u) {
            figure->cases = RELPLAN_CASES_USUAL;
        }
    }
}

static bool read_kind_and_share(relplan_cursor *cursor, core_str_t *line, relplan_step *step) {
    core_str_t word;
    if (!next_word(cursor, line, &word)) {
        return false;
    }
    step->kind = relplan_find_kind(word);
    if (step->kind == RELPLAN_NO_KIND) {
        return relplan_refuse(cursor, RELPLAN_UNKNOWN_WORD, word);
    }
    return step->kind != RELPLAN_SHARE || read_share(cursor, line, step);
}

static bool read_step_prefix(relplan_cursor *cursor, core_str_t *line) {
    core_str_t word;
    if (!next_word(cursor, line, &word)) {
        return false;
    }
    return relplan_same(word, "step") ? true : relplan_refuse(cursor, RELPLAN_UNKNOWN_WORD, word);
}

bool relplan_read_step(relplan_cursor *cursor, core_str_t line, relplan_step *step) {
    memset(step, 0, sizeof *step);
    step->line = cursor->line;
    if (!read_step_prefix(cursor, &line) || !read_kind_and_share(cursor, &line, step)) {
        return false;
    }
    while (line.len > 0u) {
        if (!read_condition(cursor, &line, step)) {
            return false;
        }
    }
    fill_figure_defaults(step);
    return true;
}
