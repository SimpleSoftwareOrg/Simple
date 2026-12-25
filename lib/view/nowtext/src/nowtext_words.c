#include "lib/fmt/jutf8/jutf8.h"
#include "lib/view/nowtext/src/nowtext_internal.h"

enum { FIRST_SHOWN = 0x20, DELETE_SIGN = 0x7F, MARK_BYTES = 3, MINUTE_MS = 60000 };

static const char unreadable[] = "\xEF\xBF\xBD";
static const char goes_on[] = "\xE2\x80\xA6";
static const char *const wide_line_ends[] = {"\xC2\x85", "\xE2\x80\xA8", "\xE2\x80\xA9"};

typedef struct clean_line {
    core_buf_t *into;
    size_t kept;
    uint32_t signs;
    uint32_t most;
    bool gap;
} clean_line;

void nowtext_put(core_buf_t *into, const char *words) {
    core_buf_put_str(into, core_str_from_cstr(words));
}

static bool add_sign(clean_line *line, const char *bytes, size_t size) {
    if (line->signs == line->most) {
        core_buf_truncate(line->into, line->kept);
        core_buf_put(line->into, goes_on, MARK_BYTES);
        return false;
    }
    if (line->signs + 1u == line->most) line->kept = core_buf_len(line->into);
    core_buf_put(line->into, bytes, size);
    line->signs++;
    return true;
}

static bool add_word_sign(clean_line *line, const char *bytes, size_t size) {
    bool joins = line->gap && line->signs != 0;
    line->gap = false;
    if (joins && !add_sign(line, " ", 1)) return false;
    return add_sign(line, bytes, size);
}

static bool is_blank(core_str_t sign) {
    unsigned char first = (unsigned char)sign.ptr[0];
    if (sign.len == 1) return first == ' ' || (first >= '\t' && first <= '\r');
    for (size_t index = 0; index < sizeof wide_line_ends / sizeof *wide_line_ends; index++) {
        if (core_str_eq(sign, core_str_from_cstr(wide_line_ends[index]))) return true;
    }
    return false;
}

static bool is_shown(core_str_t text, size_t place, size_t size) {
    const unsigned char *bytes = (const unsigned char *)text.ptr;
    if (size == 1) return bytes[place] >= FIRST_SHOWN && bytes[place] != DELETE_SIGN;
    return !json_utf8_hidden(bytes + place, size) || json_utf8_in_emoji(bytes, text.len, place);
}

bool nowtext_put_clean(core_buf_t *into, const char *before, core_str_t text, uint32_t most) {
    clean_line line = {.into = into, .most = most};
    size_t place = 0;
    size_t start = core_buf_len(into);
    bool more = true;
    nowtext_put(into, before);
    while (more && place < text.len) {
        size_t size = json_utf8_seq_len((const unsigned char *)text.ptr + place, text.len - place);
        if (size == 0) more = add_word_sign(&line, unreadable, MARK_BYTES);
        else if (is_blank((core_str_t){.ptr = text.ptr + place, .len = size})) line.gap = true;
        else if (is_shown(text, place, size)) more = add_word_sign(&line, text.ptr + place, size);
        place += size == 0 ? 1u : size;
    }
    if (line.signs == 0) core_buf_truncate(into, start);
    return line.signs != 0;
}

uint64_t nowtext_age_ms(uint64_t now_ms, uint64_t then_ms) {
    return then_ms > now_ms ? 0 : now_ms - then_ms;
}

void nowtext_put_minutes(core_buf_t *into, const char *before, uint64_t age_ms) {
    nowtext_put(into, before);
    core_buf_put_u64(into, age_ms / MINUTE_MS);
    nowtext_put(into, " min");
}
