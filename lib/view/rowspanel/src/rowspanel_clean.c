#include "lib/fmt/jutf8/jutf8.h"
#include "lib/view/rowspanel/src/rowspanel_internal.h"

enum { CLEAN_DELETE = 0x7F, ESCAPED_WEIGHT = 2 };

static const char clean_dots[] = "\xe2\x80\xa6";

typedef struct clean_sign {
    core_str_t shown;
    size_t bytes;
    size_t weight;
} clean_sign;

static clean_sign clean_as(const char *shown, size_t bytes) {
    return (clean_sign){.shown = core_str_from_cstr(shown), .bytes = bytes, .weight = 1};
}

static clean_sign clean_next(core_str_t text, size_t place) {
    const unsigned char *signs = (const unsigned char *)text.ptr;
    unsigned char first = signs[place];
    size_t bytes = json_utf8_seq_len(signs + place, text.len - place);
    if (bytes == 0) return clean_as("?", 1);
    if (first < ' ' || first == CLEAN_DELETE) return clean_as(" ", 1);
    if (json_utf8_hidden(signs + place, bytes) && !json_utf8_in_emoji(signs, text.len, place)) return clean_as("?", bytes);
    return (clean_sign){.shown = {.ptr = text.ptr + place, .len = bytes}, .bytes = bytes, .weight = first == '"' || first == '\\' ? ESCAPED_WEIGHT : bytes};
}

void rowspanel_clean(core_str_t text, size_t most, core_buf_t *line) {
    size_t used = 0;
    size_t keep = core_buf_len(line);
    size_t place = 0;
    while (place < text.len) {
        clean_sign sign = clean_next(text, place);
        used += sign.weight;
        if (used > most) {
            core_buf_truncate(line, keep);
            core_buf_put_str(line, core_str_from_cstr(clean_dots));
            return;
        }
        core_buf_put_str(line, sign.shown);
        if (used + sizeof clean_dots - 1 <= most) keep = core_buf_len(line);
        place += sign.bytes;
    }
}
