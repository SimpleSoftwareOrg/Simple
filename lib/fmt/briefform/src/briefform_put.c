#include "lib/fmt/briefform/src/briefform_internal.h"
#include "lib/fmt/jutf8/jutf8.h"

enum { FIRST_SHOWN = 0x20, DELETE_SIGN = 0x7F };

void briefform_put_word(core_buf_t *into, const char *word) {
    core_buf_put_str(into, core_str_from_cstr(word));
}

void briefform_put_heading(core_buf_t *into, const char *title) {
    briefform_put_word(into, "\n# ");
    briefform_put_word(into, title);
    core_buf_put_char(into, '\n');
}

void briefform_put_own(core_buf_t *into, core_str_t words) {
    if (words.len == 0) return;
    core_buf_put_str(into, words);
    if (words.ptr[words.len - 1u] != '\n') core_buf_put_char(into, '\n');
}

static bool is_shown(core_str_t words, size_t place, size_t step) {
    const unsigned char *bytes = (const unsigned char *)words.ptr;
    if (step == 1) return bytes[place] == '\t' || (bytes[place] >= FIRST_SHOWN && bytes[place] != DELETE_SIGN);
    return !json_utf8_hidden(bytes + place, step) || json_utf8_in_emoji(bytes, words.len, place);
}

static size_t put_sign(core_buf_t *into, core_str_t words, size_t place) {
    const unsigned char *bytes = (const unsigned char *)words.ptr;
    size_t step = json_utf8_seq_len(bytes + place, words.len - place);
    if (bytes[place] == '\n') briefform_put_word(into, "\n| ");
    else if (step > 0 && is_shown(words, place, step)) core_buf_put(into, words.ptr + place, step);
    else core_buf_put_char(into, '?');
    return step == 0 ? 1 : step;
}

void briefform_put_frame(core_buf_t *into, core_str_t words) {
    if (words.len > 0 && words.ptr[words.len - 1u] == '\n') words.len--;
    briefform_put_word(into, briefform_fixed.frame_begin);
    briefform_put_word(into, "| ");
    for (size_t place = 0; place < words.len && !core_buf_overflow(into);) place += put_sign(into, words, place);
    core_buf_put_char(into, '\n');
    briefform_put_word(into, briefform_fixed.frame_end);
}

void briefform_put_text(core_buf_t *into, const briefform_text *text) {
    if (text->outside) briefform_put_frame(into, text->words);
    else briefform_put_own(into, text->words);
}
