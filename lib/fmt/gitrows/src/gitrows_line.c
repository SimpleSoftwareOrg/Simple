#include <string.h>

#include "lib/base/core/narrow.h"
#include "lib/base/core/units.h"
#include "lib/fmt/gitrows/src/gitrows_internal.h"

enum { NUMBER_MOST = 20, HIGHEST_DIGIT = 9 };

void gitrows_pass(core_str_t *rest, size_t length) {
    rest->ptr += length;
    rest->len -= length;
}

bool gitrows_gather(gitrows_line *line, core_str_t *rest, char stop) {
    const char *found;
    size_t length;
    size_t room;
    if (rest->len == 0) return false;
    if (line->ended) line->length = 0;
    found = memchr(rest->ptr, stop, rest->len);
    length = found == NULL ? rest->len : (size_t)(found - rest->ptr);
    room = GITROWS_LINE_ROOM - line->length;
    line->ended = found != NULL && length <= room;
    if (length > room) length = room;
    memcpy(line->bytes + line->length, rest->ptr, length);
    line->length = core_at_most_u32(line->length + length, GITROWS_LINE_ROOM);
    gitrows_pass(rest, line->ended ? length + 1u : length);
    return line->ended || line->length == GITROWS_LINE_ROOM;
}

bool gitrows_object_ok(core_str_t object) {
    if (object.len != GITROWS_OBJECT_SHORT && object.len != GITROWS_OBJECT_LONG) return false;
    for (size_t index = 0; index < object.len; index++) {
        unsigned char letter = (unsigned char)object.ptr[index];
        bool is_digit = letter >= '0' && letter <= '9';
        if (!is_digit && (letter < 'a' || letter > 'f')) return false;
    }
    return true;
}

bool gitrows_number(core_str_t text, uint32_t *value) {
    *value = 0;
    if (text.len == 0 || text.len > NUMBER_MOST) return false;
    if (text.len > 1 && text.ptr[0] == '0') return false;
    for (size_t index = 0; index < text.len; index++) {
        uint32_t digit = (unsigned char)text.ptr[index] - (uint32_t)'0';
        if (digit > HIGHEST_DIGIT) return false;
        if (*value <= GITROWS_CONTENT_MOST) *value = *value * CORE_DECIMAL_BASE + digit;
    }
    return true;
}
