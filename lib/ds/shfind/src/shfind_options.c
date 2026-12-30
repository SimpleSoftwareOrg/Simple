#include <string.h>

#include "lib/ds/shfind/src/shfind_internal.h"

typedef struct flag_row {
    char letter;
    uint32_t sets;
    uint32_t clears;
} flag_row;

typedef struct long_row {
    const char *name;
    char letter;
    bool valued;
} long_row;

static const flag_row g_grep_flags[] = {{'n', SHFIND_NUMBERS, 0}, {'i', SHFIND_FOLD, 0}, {'l', SHFIND_WITH, SHFIND_WITHOUT},
    {'L', SHFIND_WITHOUT, SHFIND_WITH}, {'c', SHFIND_COUNTS, 0}, {'r', SHFIND_RECURSIVE, 0}, {'R', SHFIND_RECURSIVE | SHFIND_FOLLOW, 0},
    {'E', SHFIND_EXTENDED, 0}, {'F', SHFIND_FIXED, 0}, {'w', SHFIND_WORD, 0}, {'x', SHFIND_LINE, 0}, {'v', SHFIND_INVERT, 0},
    {'o', SHFIND_ONLY, 0}, {'h', SHFIND_NO_NAMES, SHFIND_NAMES}, {'H', SHFIND_NAMES, SHFIND_NO_NAMES}, {'q', SHFIND_QUIET, 0},
    {'s', SHFIND_SILENT, 0}, {'?', SHFIND_ASKS_HELP, 0}, {'\0', 0, 0}};

static const flag_row g_ripgrep_flags[] = {{'n', SHFIND_NUMBERS, 0}, {'i', SHFIND_FOLD, 0}, {'l', SHFIND_WITH, SHFIND_COUNTS},
    {'c', SHFIND_COUNTS, SHFIND_WITH}, {'w', SHFIND_WORD, 0}, {'F', SHFIND_FIXED, SHFIND_EXTENDED}, {'f', SHFIND_FILES, 0},
    {'?', SHFIND_ASKS_HELP, 0}, {'\0', 0, 0}};

static const long_row g_grep_longs[] = {{"--include", 'I', true}, {"--exclude", 'X', true}, {"--exclude-dir", 'D', true},
    {"--help", '?', false}, {NULL, '\0', false}};
static const long_row g_ripgrep_longs[] = {{"--files", 'f', false}, {"--help", '?', false}, {NULL, '\0', false}};

static const char *valued_letters(const shfind_run *run) {
    return run->ripgrep ? "ABCegt" : "ABCem";
}

static shfind_token take_value(const shfind_run *run, shfind_reader *reader, char letter) {
    reader->place = 0;
    reader->index++;
    if (reader->index >= run->call.count) return (shfind_token){.kind = SHFIND_UNKNOWN};
    reader->index++;
    return (shfind_token){.kind = SHFIND_VALUE, .letter = letter, .text = run->call.words[reader->index - 1u]};
}

static shfind_token read_long(const shfind_run *run, shfind_reader *reader, core_str_t word) {
    const long_row *row = run->ripgrep ? g_ripgrep_longs : g_grep_longs;
    core_str_t name = word;
    core_str_t value = {0};
    bool given = core_str_split_once(word, core_str_from_cstr("="), &name, &value);
    while (row->name != NULL && !shfind_is(name, row->name)) row++;
    if (row->name == NULL || (given && !row->valued)) return (shfind_token){.kind = SHFIND_UNKNOWN};
    if (row->valued && !given) return take_value(run, reader, row->letter);
    reader->index++;
    return (shfind_token){.kind = given ? SHFIND_VALUE : SHFIND_FLAG, .letter = row->letter, .text = value};
}

static shfind_token read_letter(const shfind_run *run, shfind_reader *reader, core_str_t word) {
    size_t place = reader->place == 0 ? 1u : reader->place;
    char letter = word.ptr[place];
    bool last = place + 1u == word.len;
    if (letter == '?' || letter == 'f') return (shfind_token){.kind = SHFIND_UNKNOWN};
    if (shfind_one_of(letter, valued_letters(run))) {
        if (last) return take_value(run, reader, letter);
        if (run->ripgrep && word.ptr[place + 1u] == '=') return (shfind_token){.kind = SHFIND_UNKNOWN};
        reader->place = 0;
        reader->index++;
        return (shfind_token){.kind = SHFIND_VALUE, .letter = letter, .text = shfind_behind(word, place + 1u)};
    }
    reader->place = last ? 0 : place + 1u;
    reader->index += last ? 1u : 0u;
    return (shfind_token){.kind = SHFIND_FLAG, .letter = letter};
}

enum { SHORTEST_OPTION = sizeof "-n" - 1 };

shfind_token shfind_read(const shfind_run *run, shfind_reader *reader) {
    if (reader->index < run->call.count && !reader->plain && shfind_is(run->call.words[reader->index], "--")) {
        reader->plain = true;
        reader->index++;
    }
    if (reader->index >= run->call.count) return (shfind_token){0};
    core_str_t word = run->call.words[reader->index];
    if (reader->plain || word.len < SHORTEST_OPTION || word.ptr[0] != '-') {
        reader->index++;
        return (shfind_token){.kind = SHFIND_WORD_GIVEN, .text = word};
    }
    if (word.ptr[1] == '-') return read_long(run, reader, word);
    return read_letter(run, reader, word);
}

static bool take_flag(shfind_run *run, char letter) {
    const flag_row *row = run->ripgrep ? g_ripgrep_flags : g_grep_flags;
    while (row->letter != '\0' && row->letter != letter) row++;
    run->options.flags = (run->options.flags & ~row->clears) | row->sets;
    if (shfind_has(run, SHFIND_FIXED) && shfind_has(run, SHFIND_EXTENDED)) return false;
    return row->letter != '\0';
}

static bool add_pattern(shfind_run *run, core_str_t text) {
    shfind_pattern *pattern = &run->pattern;
    size_t feed = run->options.has_pattern ? 1u : 0u;
    if (text.len + feed > sizeof pattern->text - pattern->length) return false;
    if (feed != 0) pattern->text[pattern->length] = '\n';
    if (text.len != 0) memcpy(pattern->text + pattern->length + feed, text.ptr, text.len);
    pattern->length += feed + text.len;
    run->options.has_pattern = true;
    return !run->ripgrep || text.len == 0 || memchr(text.ptr, '\n', text.len) == NULL;
}

static bool add_glob(shfind_run *run, shfind_token token) {
    shfind_options *options = &run->options;
    if (token.letter == 'D') {
        while (token.text.len > 1 && token.text.ptr[token.text.len - 1u] == '/') token.text.len--;
    }
    if (options->glob_count == SHFIND_GLOBS || !shfind_glob_ok(run, token.text)) return false;
    options->globs[options->glob_count] = (shfind_glob){token.text, token.letter};
    options->glob_count++;
    return true;
}

static bool take_count(shfind_run *run, shfind_token token) {
    shfind_options *options = &run->options;
    uint64_t number = 0;
    if (!shfind_number(token.text, &number)) return false;
    if (token.letter == 'A') options->after = number;
    if (token.letter == 'B') options->before = number;
    if (token.letter == 'C') options->around = number;
    if (token.letter == 'm') options->most = number;
    return true;
}

static bool take_type(shfind_run *run, core_str_t name) {
    uint32_t type = 0;
    if (!shfind_type_of(name, &type)) return false;
    run->options.types |= type;
    return true;
}

static bool take_word(shfind_run *run, shfind_token token) {
    if (token.kind == SHFIND_FLAG) return take_flag(run, token.letter);
    if (token.kind == SHFIND_WORD_GIVEN) {
        run->options.operands++;
        return true;
    }
    if (token.kind != SHFIND_VALUE) return false;
    if (token.letter == 'e') return add_pattern(run, token.text);
    if (token.letter == 't') return take_type(run, token.text);
    return shfind_one_of(token.letter, "gIXD") ? add_glob(run, token) : take_count(run, token);
}

static bool take_first_operand(shfind_run *run) {
    shfind_token token = shfind_read(run, &run->reader);
    if (run->options.has_pattern || shfind_has(run, SHFIND_FILES)) {
        run->reader = (shfind_reader){.index = 1};
        return true;
    }
    while (token.kind != SHFIND_END && token.kind != SHFIND_WORD_GIVEN) token = shfind_read(run, &run->reader);
    if (token.kind == SHFIND_END) return false;
    run->options.operands--;
    return add_pattern(run, token.text);
}

static void settle_context(shfind_options *options, bool ripgrep) {
    options->context = options->before != shfind_not_given || options->after != shfind_not_given || options->around != shfind_not_given;
    if (options->around == shfind_not_given) options->around = 0;
    if (options->before == shfind_not_given) options->before = options->around;
    if (options->after == shfind_not_given) options->after = options->around;
    if (ripgrep) options->context = options->before != 0 || options->after != 0;
}

static bool are_at_odds(const shfind_run *run) {
    const uint32_t parts_of_others = SHFIND_ONLY | SHFIND_INVERT | SHFIND_LINE;
    if ((run->options.flags & parts_of_others) == parts_of_others) return true;
    return shfind_has(run, SHFIND_QUIET) && run->options.most > 1 && run->options.most != shfind_not_given;
}

bool shfind_read_options(shfind_run *run) {
    shfind_options *options = &run->options;
    shfind_reader reader = {.index = 1};
    shfind_token token = {0};
    options->flags = run->ripgrep ? SHFIND_EXTENDED | SHFIND_RECURSIVE : 0;
    options->before = shfind_not_given;
    options->after = shfind_not_given;
    options->around = shfind_not_given;
    options->most = shfind_not_given;
    for (token = shfind_read(run, &reader); token.kind != SHFIND_END; token = shfind_read(run, &reader)) {
        if (!take_word(run, token)) return false;
    }
    settle_context(options, run->ripgrep);
    run->reader = (shfind_reader){.index = 1};
    if (are_at_odds(run)) return false;
    return shfind_has(run, SHFIND_ASKS_HELP) || take_first_operand(run);
}
