#include "tools/lake/command/kind/src/command_names.h"

#include <string.h>

enum { COMMAND_MOST_DIGITS = 5 };

static bool is_digit(char byte) {
    return byte >= '0' && byte <= '9';
}

static bool is_letter(char byte) {
    return (byte >= 'a' && byte <= 'z') || (byte >= 'A' && byte <= 'Z');
}

static bool is_allowed(char byte) {
    if (is_letter(byte) || is_digit(byte)) return true;
    return byte == '_' || byte == '.' || byte == '+' || byte == '-';
}

bool command_word_ok(core_str_t word) {
    uint32_t digits = 0;
    size_t index;
    if (word.len == 0 || word.len > COMMAND_WORD_BYTES || word.ptr[0] == '-') return false;
    for (index = 0; index < word.len; index++) {
        if (!is_allowed(word.ptr[index])) return false;
        if (is_digit(word.ptr[index])) digits++;
    }
    return digits <= COMMAND_MOST_DIGITS;
}

size_t command_identifier_length(core_str_t text) {
    size_t length = 0;
    if (text.len > 0 && is_digit(text.ptr[0])) return 0;
    while (length < text.len && (text.ptr[length] == '_' || is_letter(text.ptr[length]) || is_digit(text.ptr[length]))) length++;
    return length;
}

core_str_t command_name_text(const command_name *name) {
    core_str_t text = {name->text, name->length};
    return text;
}

static bool next_plain(core_str_t raw, size_t *position, char *byte) {
    while (*position < raw.len) {
        *byte = raw.ptr[(*position)++];
        if (*byte == '\\' && *position < raw.len && raw.ptr[*position] == '\n') {
            ++*position;
        } else if (*byte != '\'' && *byte != '"' && *byte != '\\') {
            return true;
        }
    }
    return false;
}

bool command_same_plain(core_str_t raw, core_str_t plain) {
    size_t same = 0;
    size_t position = 0;
    char byte;
    while (next_plain(raw, &position, &byte)) {
        if (same == plain.len || plain.ptr[same] != byte) return false;
        same++;
    }
    return same == plain.len;
}

void command_name_unknown(command_name *name) {
    name->text[0] = '?';
    name->length = 1;
}

void command_name_word(command_name *name, core_str_t raw) {
    size_t position = 0;
    char byte;
    name->length = 0;
    while (name->length <= COMMAND_WORD_BYTES && next_plain(raw, &position, &byte)) name->text[name->length++] = byte;
    if (!command_word_ok(command_name_text(name))) command_name_unknown(name);
}

void command_name_file(command_name *name, core_str_t raw) {
    size_t start = raw.len;
    core_str_t file;
    while (start > 0 && raw.ptr[start - 1] != '/') start--;
    file.ptr = raw.ptr + start;
    file.len = raw.len - start;
    command_name_word(name, file);
    if (memchr(raw.ptr, '=', raw.len) != NULL) command_name_unknown(name);
}

void command_name_join(command_name *name, const command_name *word) {
    if ((size_t)name->length + 1 + word->length > sizeof name->text) return;
    name->text[name->length++] = ' ';
    memcpy(name->text + name->length, word->text, word->length);
    name->length = (uint8_t)(name->length + word->length);
}

void command_pick(command_picks *picks, const command_name *name) {
    uint32_t index;
    for (index = 0; index < picks->count; index++) {
        if (core_str_eq(command_name_text(&picks->names[index]), command_name_text(name))) return;
    }
    if (picks->count < COMMAND_PICKS) picks->names[picks->count++] = *name;
}

static void put_picks(core_buf_t *line, const command_picks *picks) {
    uint32_t index;
    for (index = 0; index < picks->count; index++) {
        if (index > 0) core_buf_put_char(line, '+');
        core_buf_put_str(line, command_name_text(&picks->names[index]));
    }
}

bool command_picks_write(const command_scan *scan, core_buf_t *kind) {
    const command_picks *picks = scan->heavy.count > 0 ? &scan->heavy : &scan->light;
    char text[COMMAND_KIND_BYTES + 1];
    core_buf_t line;
    if (!core_buf_init(&line, text, sizeof text)) return false;
    if (scan->lost || (picks->count == 0 && !scan->waits)) {
        core_buf_put_char(&line, '?');
    } else {
        if (scan->waits) core_buf_put_str(&line, core_str_from_cstr("sleep:"));
        if (picks->count == 0) core_buf_put_str(&line, core_str_from_cstr("sleep"));
        put_picks(&line, picks);
    }
    core_buf_put_str(kind, core_buf_str(&line));
    return !core_buf_overflow(&line) && !core_buf_overflow(kind);
}
