#include <string.h>

#include "lib/ds/shgit/src/shgit_internal.h"

enum { BYTE_DEL = 127, BYTE_SPACE = 32, OCTAL_SHIFT_HIGH = 6, OCTAL_SHIFT_MID = 3, OCTAL_MASK = 7 };

static bool needs_quotes(core_str_t path) {
    for (size_t index = 0; index < path.len; index++) {
        uint8_t byte = (uint8_t)path.ptr[index];
        if (byte < BYTE_SPACE || byte == BYTE_DEL || byte == '"' || byte == '\\') return true;
    }
    return false;
}

static char short_escape(uint8_t byte) {
    static const char table[] = "abtnvfr";
    if (byte >= 7u && byte <= 13u) return table[byte - 7u];
    if (byte == '"') return '"';
    if (byte == '\\') return '\\';
    return '\0';
}

static size_t write_escaped_byte(char *into, uint8_t byte) {
    char single = short_escape(byte);
    if (single != '\0') {
        into[0] = '\\';
        into[1] = single;
        return 2u;
    }
    if (byte < BYTE_SPACE || byte == BYTE_DEL) {
        into[0] = '\\';
        into[1] = "01234567"[(byte >> OCTAL_SHIFT_HIGH) & OCTAL_MASK];
        into[2] = "01234567"[(byte >> OCTAL_SHIFT_MID) & OCTAL_MASK];
        into[3] = "01234567"[byte & OCTAL_MASK];
        return 4u;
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
        if ((byte & 0xC0u) != 0x80u) count++;
    }
    return count;
}
