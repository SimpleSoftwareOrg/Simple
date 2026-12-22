#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#include "systems/factory_work/run/run_tools/run_tools_text.h"

enum { HIDE_PREFIX_MIN = 16, HIDE_MIXED_MIN = 32, HIDE_SPACE = 0x20, HIDE_DELETE = 0x7F };

static const char *const key_heads[] = {"sk-",   "ghp_", "gho_", "ghu_", "ghs_", "ghr_", "github_pat_",
                                        "xoxb-", "xoxp-", "AKIA", "AIza", "eyJ"};

static const char *const key_names[] = {"KEY=", "TOKEN=", "SECRET=", "PASSWORD="};

static const char *const open_roots[] = {"work", "cache", "tmp", "usr", "bin", "lib", "lib64", "etc", "opt", "dev", "proc"};

static unsigned char byte_at(core_str_t line, size_t place) {
    const unsigned char *bytes = (const unsigned char *)line.ptr;
    return bytes[place];
}

static bool is_upper(unsigned char byte) {
    return byte >= 'A' && byte <= 'Z';
}

static bool is_lower(unsigned char byte) {
    return byte >= 'a' && byte <= 'z';
}

static bool is_digit(unsigned char byte) {
    return byte >= '0' && byte <= '9';
}

static bool in_word(unsigned char byte) {
    return is_upper(byte) || is_lower(byte) || is_digit(byte) || byte == '_' || byte == '-';
}

static bool in_path(unsigned char byte) {
    static const unsigned char stops[] = "\"'`,;:()[]{}<>|\\";
    if (byte <= HIDE_SPACE || byte == HIDE_DELETE) return false;
    for (size_t index = 0; index + 1u < sizeof stops; index++) {
        if (byte == stops[index]) return false;
    }
    return true;
}

static size_t word_bytes(core_str_t line, size_t place) {
    size_t end = place;
    while (end < line.len && in_word(byte_at(line, end))) end++;
    return end - place;
}

static size_t path_bytes(core_str_t line, size_t place) {
    size_t end = place;
    while (end < line.len && in_path(byte_at(line, end))) end++;
    return end - place;
}

static bool is_mixed(core_str_t word) {
    bool upper = false;
    bool lower = false;
    bool digit = false;
    for (size_t index = 0; index < word.len; index++) {
        unsigned char byte = byte_at(word, index);
        upper = upper || is_upper(byte);
        lower = lower || is_lower(byte);
        digit = digit || is_digit(byte);
    }
    return upper && lower && digit;
}

static bool is_key(core_str_t word) {
    if (word.len < HIDE_PREFIX_MIN) return false;
    for (size_t index = 0; index < sizeof key_heads / sizeof key_heads[0]; index++) {
        if (core_str_starts_with(word, core_str_from_cstr(key_heads[index]))) return true;
    }
    return word.len >= HIDE_MIXED_MIN && is_mixed(word);
}

static bool after_name(core_str_t line, size_t place) {
    for (size_t index = 0; index < sizeof key_names / sizeof key_names[0]; index++) {
        core_str_t name = core_str_from_cstr(key_names[index]);
        if (place < name.len) continue;
        if (core_str_eq((core_str_t){.ptr = line.ptr + (place - name.len), .len = name.len}, name)) return true;
    }
    return false;
}

static bool after_flag(core_str_t line, size_t place) {
    if (place < 2u || byte_at(line, place - 2u) != '-' || !is_upper(byte_at(line, place - 1u))) return false;
    return place == 2u || !in_word(byte_at(line, place - 3u));
}

static bool starts_path(core_str_t line, size_t place) {
    unsigned char before;
    if (place == 0u) return true;
    before = byte_at(line, place - 1u);
    if (place > 1u && byte_at(line, place - 2u) == '\\') return true;
    if (after_flag(line, place)) return true;
    return !in_path(before) || before == '=';
}

static bool is_open_root(core_str_t name) {
    for (size_t index = 0; index < sizeof open_roots / sizeof open_roots[0]; index++) {
        if (core_str_eq(name, core_str_from_cstr(open_roots[index]))) return true;
    }
    return false;
}

static core_str_t root_name(core_str_t line, size_t root) {
    core_str_t name = {.ptr = line.ptr + root, .len = 0};
    while (root + name.len < line.len && byte_at(line, root + name.len) != '/' && in_path(byte_at(line, root + name.len))) {
        name.len++;
    }
    return name;
}

static size_t hidden_path(core_str_t line, size_t place) {
    size_t root = place;
    core_str_t name;
    if (byte_at(line, place) != '/' || !starts_path(line, place)) return 0;
    while (root < line.len && byte_at(line, root) == '/') root++;
    if (root - place == 2u || root >= line.len || is_digit(byte_at(line, root))) return 0;
    name = root_name(line, root);
    if (name.len == 0u || is_open_root(name)) return 0;
    return path_bytes(line, place);
}

size_t run_tools_hidden(core_str_t line, size_t place) {
    size_t length;
    if (line.ptr == NULL || place >= line.len) return 0;
    if (after_name(line, place)) return path_bytes(line, place);
    length = word_bytes(line, place);
    if (length > 0u) return is_key((core_str_t){.ptr = line.ptr + place, .len = length}) ? length : 0;
    return hidden_path(line, place);
}

static void put_hidden(core_buf_t *text, size_t count) {
    for (size_t index = 0; index < count; index++) core_buf_put_char(text, '*');
}

static void put_shown(core_buf_t *text, core_str_t part) {
    unsigned char byte = byte_at(part, 0);
    if (byte < HIDE_SPACE || byte == HIDE_DELETE) core_buf_put_char(text, ' ');
    else core_buf_put_str(text, part);
}

size_t run_tools_step(core_str_t line, size_t place, bool *hide) {
    size_t hidden = run_tools_hidden(line, place);
    size_t shown = hidden > 0u ? hidden : word_bytes(line, place);
    *hide = hidden > 0u;
    return shown > 0u ? shown : 1u;
}

void run_tools_put_line(core_buf_t *text, core_str_t line) {
    size_t place = 0;
    while (place < line.len) {
        bool hide = false;
        size_t step = run_tools_step(line, place, &hide);
        if (hide) put_hidden(text, step);
        else put_shown(text, (core_str_t){.ptr = line.ptr + place, .len = step});
        place += step;
    }
}
