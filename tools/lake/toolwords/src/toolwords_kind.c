#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>
#include <string.h>

#include "lib/base/core/buf.h"
#include "tools/lake/toolwords/toolwords.h"

static bool is_word_byte(char byte) {
    bool lower = byte >= 'a' && byte <= 'z';
    bool digit = byte >= '0' && byte <= '9';
    return lower || digit || byte == '-' || byte == '_';
}

static bool is_before_ws(char byte) {
    return byte == ' ' || byte == '\t' || byte == '\n' || byte == ';' || byte == '&' || byte == '|' || byte == '(';
}

static bool is_blank(char byte) {
    return byte == ' ' || byte == '\t';
}

static bool match_word(core_str_t rest, core_str_t word) {
    if (!core_str_starts_with(rest, word)) return false;
    return rest.len == word.len || !is_word_byte(rest.ptr[word.len]);
}

static const char *find_own_word(core_str_t rest) {
    static const char *const names[] = {"results", "wait", "done", "scope", "row", "move", "prove", "help"};
    size_t index;
    for (index = 0; index < sizeof names / sizeof names[0]; index++) {
        if (match_word(rest, core_str_from_cstr(names[index]))) return names[index];
    }
    return NULL;
}

static const char *word_after_ws(core_str_t command, size_t start) {
    size_t position = start + 2;
    core_str_t rest;
    if (start > 0 && !is_before_ws(command.ptr[start - 1])) return NULL;
    if (command.ptr[start] != 'w' || command.ptr[start + 1] != 's') return NULL;
    while (position < command.len && is_blank(command.ptr[position])) position++;
    if (position == start + 2) return NULL;
    rest = (core_str_t){command.ptr + position, command.len - position};
    return find_own_word(rest);
}

static const char *own_word(core_str_t command) {
    size_t position;
    for (position = 0; position + 2 < command.len; position++) {
        const char *found = word_after_ws(command, position);
        if (found != NULL) return found;
    }
    return NULL;
}

static void put_name(core_buf_t *out, core_str_t name, core_str_t command) {
    const core_str_t word_shell = {"ws", 2};
    const core_str_t word_prefix = {"ws ", 3};
    const char *own;
    if (core_str_eq(name, word_shell)) {
        own = own_word(command);
        if (own != NULL) {
            core_buf_put_str(out, word_prefix);
            core_buf_put_str(out, core_str_from_cstr(own));
            return;
        }
    }
    core_buf_put_str(out, name);
}

static bool write_unknown(char kind[TOOLWORDS_KIND_BYTES], uint8_t *length) {
    kind[0] = '?';
    *length = 1;
    return true;
}

static bool finish_kind(const core_buf_t *out, char kind[TOOLWORDS_KIND_BYTES], uint8_t *length) {
    size_t size = core_buf_len(out);
    if (core_buf_overflow(out) || size == 0 || size > TOOLWORDS_KIND_BYTES) return write_unknown(kind, length);
    memcpy(kind, core_buf_cstr(out), size);
    *length = (uint8_t)(size & UINT8_MAX);
    return true;
}

static core_str_t put_sleep(core_buf_t *out, core_str_t raw) {
    const core_str_t sleep_mark = {"sleep:", 6};
    if (!core_str_starts_with(raw, sleep_mark)) return raw;
    core_buf_put_str(out, sleep_mark);
    raw.ptr += sleep_mark.len;
    raw.len -= sleep_mark.len;
    return raw;
}

static bool rewrite_kind(core_str_t raw, core_str_t command, char kind[TOOLWORDS_KIND_BYTES], uint8_t *length) {
    const core_str_t plus = {"+", 1};
    char built[TOOLWORDS_KIND_BYTES + 1];
    core_buf_t out;
    core_str_t part;
    core_str_t rest;
    core_buf_init(&out, built, sizeof built);
    raw = put_sleep(&out, raw);
    while (core_str_split_once(raw, plus, &part, &rest)) {
        put_name(&out, part, command);
        core_buf_put_char(&out, '+');
        raw = rest;
    }
    put_name(&out, raw, command);
    return finish_kind(&out, kind, length);
}

bool toolwords_kind(command_scan *scan, core_str_t command, char kind[TOOLWORDS_KIND_BYTES], uint8_t *length) {
    static const command_words none = {NULL, 0};
    char raw_text[COMMAND_KIND_BYTES + 1];
    core_buf_t raw;
    if (scan == NULL || kind == NULL || length == NULL) return false;
    core_buf_init(&raw, raw_text, sizeof raw_text);
    if (!command_kind(scan, &none, command, &raw) || core_buf_overflow(&raw) || core_buf_len(&raw) == 0) {
        return write_unknown(kind, length);
    }
    return rewrite_kind(core_buf_str(&raw), command, kind, length);
}
