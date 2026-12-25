#include <stddef.h>

#include "lib/fmt/jutf8/jutf8.h"
#include "lib/view/face/src/face_internal.h"

enum { FACE_FIRST_PRINTABLE = 0x20, FACE_DELETE_BYTE = 0x7F };

static bool face_name_byte(unsigned char byte, bool first) {
    if (byte >= 'a' && byte <= 'z') return true;
    return !first && ((byte >= '0' && byte <= '9') || byte == '_');
}

bool face_name_sound(const char *name) {
    core_str_t text = core_str_from_cstr(name);
    if (text.len == 0 || text.len > FACE_WORD_BYTES) return false;
    for (size_t place = 0; place < text.len; place++) {
        if (!face_name_byte((unsigned char)text.ptr[place], place == 0)) return false;
    }
    return true;
}

bool face_line_sound(const char *line, uint32_t most) {
    core_str_t text = core_str_from_cstr(line);
    size_t place = 0;
    if (text.len == 0 || text.len > most) return false;
    while (place < text.len) {
        unsigned char byte = (unsigned char)text.ptr[place];
        size_t length = json_utf8_seq_len((const unsigned char *)text.ptr + place, text.len - place);
        if (length == 0 || byte < FACE_FIRST_PRINTABLE || byte == FACE_DELETE_BYTE) return false;
        place += length;
    }
    return true;
}

bool face_same(const char *one, const char *other) {
    return core_str_eq(core_str_from_cstr(one), core_str_from_cstr(other));
}
