#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#include "lib/base/core/parse.h"
#include "lib/base/core/str.h"
#include "lib/ds/guardfiles/src/guardfiles_internal.h"

#define PIECE(text) {(text), sizeof(text) - 1}

static const core_str_t tab = PIECE("\t");
static const core_str_t slash = PIECE("/");
static const core_str_t comma = PIECE(",");
static const core_str_t colon = PIECE(":");
static const core_str_t numbers_word = PIECE("numbers=");
static const core_str_t words_word = PIECE("words=");
static const core_str_t looser_word = PIECE("looser=");

static const core_str_t ways[GUARDFILES_WAYS] = {
    [GUARDFILES_LINES_OPEN] = PIECE("lines_open"),   [GUARDFILES_LINES_SHUT] = PIECE("lines_shut"),
    [GUARDFILES_NUMBERS_MAX] = PIECE("numbers_max"), [GUARDFILES_NUMBERS_MIN] = PIECE("numbers_min"),
    [GUARDFILES_TOML_LISTS] = PIECE("toml_lists"),   [GUARDFILES_JUDGE_ITSELF] = PIECE("judge"),
    [GUARDFILES_SEALED] = PIECE("sealed"),           [GUARDFILES_WATCHED] = PIECE("watched"),
};

static core_str_t without_last_slash(core_str_t path) {
    if (path.len != 0 && path.ptr[path.len - 1] == '/') path.len--;
    return path;
}

bool guardfiles_clean_path(core_str_t path) {
    core_str_t part, rest = path;
    bool more = true;
    while (more) {
        more = core_str_split_once(rest, slash, &part, &rest);
        if (part.len == 0 || core_str_eq(part, (core_str_t)PIECE(".")) || core_str_eq(part, (core_str_t)PIECE(".."))) return false;
    }
    return true;
}

bool guardfiles_covers(core_str_t rule_path, core_str_t path) {
    if (!core_str_starts_with(path, rule_path)) return false;
    return path.len == rule_path.len || path.ptr[rule_path.len] == '/';
}

static bool read_column(core_str_t text, uint32_t *mask) {
    uint64_t column = 0;
    uint32_t bit;
    if (!core_parse_u64(text, &column) || column == 0 || column > GUARDFILES_COLUMNS) return false;
    bit = 1U << (column - 1);
    if ((*mask & bit) != 0) return false;
    *mask |= bit;
    return true;
}

static bool read_numbers(core_str_t text, guardfiles_rule *rule) {
    core_str_t part;
    bool more = true;
    if (rule->numbers != 0 || rule->way != GUARDFILES_LINES_OPEN) return false;
    while (more) {
        more = core_str_split_once(text, comma, &part, &text);
        if (!read_column(part, &rule->numbers)) return false;
    }
    return true;
}

uint32_t guardfiles_times_in(core_str_t words, core_str_t wanted) {
    core_str_t word;
    uint32_t times = 0;
    bool more = true;
    while (more) {
        more = core_str_split_once(words, comma, &word, &words);
        if (core_str_eq(word, wanted)) times++;
    }
    return times;
}

static bool good_word(core_str_t words, core_str_t word) {
    return word.len != 0 && core_str_find(word, colon) == CORE_NPOS && guardfiles_times_in(words, word) == 1;
}

static bool good_words(core_str_t words) {
    core_str_t word;
    core_str_t rest = words;
    uint32_t count = 0;
    bool more = true;
    while (more) {
        more = core_str_split_once(rest, comma, &word, &rest);
        count++;
        if (count > GUARDFILES_LOOSER_WORDS || !good_word(words, word)) return false;
    }
    return true;
}

static bool read_looser(core_str_t text, guardfiles_rule *rule) {
    core_str_t column;
    if (rule->looser != 0 || rule->way != GUARDFILES_LINES_SHUT) return false;
    if (!core_str_split_once(text, colon, &column, &rule->looser_words)) return false;
    return read_column(column, &rule->looser) && good_words(rule->looser_words);
}

static bool value_of(core_str_t option, core_str_t name, core_str_t *value) {
    return core_str_starts_with(option, name) && core_str_split_once(option, name, NULL, value);
}

static bool read_option(core_str_t option, guardfiles_rule *rule) {
    core_str_t value;
    if (value_of(option, numbers_word, &value)) return read_numbers(value, rule);
    if (value_of(option, looser_word, &value)) return read_looser(value, rule);
    return value_of(option, words_word, &value) && rule->words == 0 && read_column(value, &rule->words);
}

static bool read_options(core_str_t options, guardfiles_rule *rule) {
    core_str_t option;
    while (guardfiles_next_word(&options, &option)) {
        if (rule->way > GUARDFILES_LINES_SHUT || !read_option(option, rule)) return false;
    }
    return ((rule->numbers | rule->looser) & rule->words) == 0;
}

static bool read_rule(core_str_t line, guardfiles_rule *rule) {
    core_str_t way, rest;
    *rule = (guardfiles_rule){.way = 0};
    if (!core_str_split_once(line, tab, &rule->path, &rest)) return false;
    rule->path = without_last_slash(rule->path);
    if (!guardfiles_clean_path(rule->path) || !guardfiles_next_word(&rest, &way)) return false;
    while (rule->way < GUARDFILES_WAYS && !core_str_eq(ways[rule->way], way)) rule->way++;
    if (rule->way == GUARDFILES_WAYS) return false;
    if (rule->way != GUARDFILES_TOML_LISTS) return read_options(rest, rule);
    rule->keys = rest;
    return guardfiles_known_keys(rest);
}

bool guardfiles_read_list(guardfiles_space *space, const guardfiles_file *list) {
    guardfiles_row line;
    uint32_t place = 0;
    uint32_t size = list->there ? list->size : 0;
    space->rule_count = 0;
    while (guardfiles_next_line(list->bytes, size, &place, &line)) {
        if (space->rule_count == GUARDFILES_LIST_LINES) return false;
        if (!read_rule((core_str_t){list->bytes + line.at, line.size}, &space->rules[space->rule_count])) return false;
        space->rule_count++;
    }
    return true;
}
