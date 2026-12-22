#include <string.h>

#include "tools/e2e/app/src/new_lines.h"

typedef struct new_lines_place {
    const char *text;
    size_t bytes;
    size_t before;
} new_lines_place;

static const char LINE_BREAK[2] = {'\n', ' '};

static const new_lines_place BREAK_PLACES[] = {
    {.text = "\\\\u000a", .bytes = 7, .before = 0},
    {.text = "{\"name\":\"", .bytes = 9, .before = 0},
    {.text = "\",\"inputSchema\":", .bytes = 16, .before = 0},
    {.text = "},\"", .bytes = 3, .before = 2},
};

static bool stands_at(core_str_t text, size_t index, const char *wanted, size_t bytes) {
    return bytes <= text.len - index && memcmp(text.ptr + index, wanted, bytes) == 0;
}

static bool breaks_before(core_str_t text, size_t index) {
    for (size_t row = 0; row < sizeof BREAK_PLACES / sizeof BREAK_PLACES[0]; row++) {
        const new_lines_place *place = &BREAK_PLACES[row];
        if (index >= place->before && stands_at(text, index - place->before, place->text, place->bytes)) return true;
    }
    return false;
}

bool new_lines_split(core_str_t text, core_buf_t *into) {
    if (into == NULL || (text.ptr == NULL && text.len > 0)) return false;
    for (size_t index = 0; index < text.len; index++) {
        if (stands_at(text, index, LINE_BREAK, sizeof LINE_BREAK)) return false;
        if (breaks_before(text, index)) core_buf_put(into, LINE_BREAK, sizeof LINE_BREAK);
        core_buf_put_char(into, text.ptr[index]);
    }
    return !core_buf_overflow(into);
}

bool new_lines_join(core_str_t lines, core_buf_t *into) {
    size_t index = 0;
    if (into == NULL || (lines.ptr == NULL && lines.len > 0)) return false;
    while (index < lines.len) {
        if (stands_at(lines, index, LINE_BREAK, sizeof LINE_BREAK)) {
            index += sizeof LINE_BREAK;
        } else {
            core_buf_put_char(into, lines.ptr[index]);
            index++;
        }
    }
    return !core_buf_overflow(into);
}
