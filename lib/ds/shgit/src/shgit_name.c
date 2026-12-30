#include <string.h>

#include "lib/ds/shgit/src/shgit_internal.h"
#include "lib/fmt/jutf8/jutf8.h"

enum { BYTE_DEL = 127, BYTE_SPACE = 32, OCTAL_SHIFT_HIGH = 6, OCTAL_SHIFT_MID = 3, OCTAL_MASK = 7 };
enum { BACKSLASH, OCTAL_HIGH, OCTAL_MID, OCTAL_LOW, OCTAL_ESCAPE, ESCAPE_LETTER = 1, LETTER_ESCAPE };

static bool needs_quotes(core_str_t path) {
    for (size_t index = 0; index < path.len; index++) {
        uint8_t byte = (uint8_t)path.ptr[index];
        if (byte < BYTE_SPACE || byte == BYTE_DEL || byte == '"' || byte == '\\') return true;
    }
    return false;
}

static char short_escape(uint8_t byte) {
    static const char table[] = "abtnvfr";
    if (byte >= '\a' && byte <= '\r') return table[byte - '\a'];
    if (byte == '"') return '"';
    if (byte == '\\') return '\\';
    return '\0';
}

static size_t write_escaped_byte(char *into, uint8_t byte) {
    char single = short_escape(byte);
    if (single != '\0') {
        into[BACKSLASH] = '\\';
        into[ESCAPE_LETTER] = single;
        return LETTER_ESCAPE;
    }
    if (byte < BYTE_SPACE || byte == BYTE_DEL) {
        into[BACKSLASH] = '\\';
        into[OCTAL_HIGH] = "01234567"[(byte >> OCTAL_SHIFT_HIGH) & OCTAL_MASK];
        into[OCTAL_MID] = "01234567"[(byte >> OCTAL_SHIFT_MID) & OCTAL_MASK];
        into[OCTAL_LOW] = "01234567"[byte & OCTAL_MASK];
        return OCTAL_ESCAPE;
    }
    into[0] = (char)byte;
    return 1u;
}

static core_str_t format_plain(char *into, core_str_t prefix, core_str_t path) {
    size_t length = prefix.len;
    memcpy(into, prefix.ptr, prefix.len);
    memcpy(into + length, path.ptr, path.len);
    length += path.len;
    if (memchr(path.ptr, ' ', path.len) != NULL) {
        into[length] = '\t';
        length++;
    }
    return (core_str_t){into, length};
}

static core_str_t format_quoted(char *into, core_str_t prefix, core_str_t path) {
    size_t length = 1u;
    into[0] = '"';
    memcpy(into + length, prefix.ptr, prefix.len);
    length += prefix.len;
    for (size_t index = 0; index < path.len; index++) {
        length += write_escaped_byte(into + length, (uint8_t)path.ptr[index]);
    }
    into[length] = '"';
    length++;
    return (core_str_t){into, length};
}

static core_str_t format_name(shgit_run *run, size_t slot, core_str_t prefix, core_str_t path) {
    if (!needs_quotes(path)) return format_plain(run->names[slot], prefix, path);
    return format_quoted(run->names[slot], prefix, path);
}

core_str_t shgit_shown(shgit_run *run, size_t slot, core_str_t prefix, core_str_t path) {
    return shgit_no_tab(format_name(run, slot, prefix, path));
}

core_str_t shgit_shown_tab(shgit_run *run, size_t slot, core_str_t prefix, core_str_t path) {
    return format_name(run, slot, prefix, path);
}

core_str_t shgit_no_tab(core_str_t name) {
    if (name.len > 0 && name.ptr[name.len - 1u] == '\t') name.len--;
    return name;
}

size_t shgit_letters(core_str_t text) {
    size_t count = 0;
    for (size_t index = 0; index < text.len; index++) {
        uint8_t byte = (uint8_t)text.ptr[index];
        if ((byte & ~UTF8_CONTINUATION_MASK) != UTF8_CONTINUATION) count++;
    }
    return count;
}
