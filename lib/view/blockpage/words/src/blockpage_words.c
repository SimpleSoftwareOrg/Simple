#include "lib/view/blockpage/words/blockpage_words.h"

#include "lib/fmt/jutf8/jutf8.h"

enum { WORDS_CONTROL = 0x20, WORDS_DELETE = 0x7F };

typedef enum { WORDS_LEFT_OUT = 0, WORDS_SPACE, WORDS_SEEN, WORDS_BROKEN } words_kind;

typedef struct words_sign {
    core_str_t bytes;
    words_kind kind;
    uint8_t reserved[4];
} words_sign;

static const char *const words_line_ends[] = {"\xc2\x85", "\u2028", "\u2029"};

static words_kind words_unseen(core_str_t sign) {
    for (size_t index = 0; index < sizeof words_line_ends / sizeof *words_line_ends; index++) {
        if (core_str_eq(sign, core_str_from_cstr(words_line_ends[index]))) return WORDS_SPACE;
    }
    return WORDS_LEFT_OUT;
}

static words_sign words_at(core_str_t words, size_t place) {
    const unsigned char *bytes = (const unsigned char *)words.ptr;
    size_t taken = json_utf8_seq_len(bytes + place, words.len - place);
    words_sign sign = {.bytes = {.ptr = words.ptr + place, .len = taken == 0 ? 1 : taken}, .kind = WORDS_SEEN};
    if (taken == 0) {
        sign.kind = WORDS_BROKEN;
    } else if (bytes[place] <= WORDS_CONTROL || bytes[place] == WORDS_DELETE) {
        sign.kind = WORDS_SPACE;
    } else if (json_utf8_hidden(bytes + place, taken) && !json_utf8_in_emoji(bytes, words.len, place)) {
        sign.kind = words_unseen(sign.bytes);
    }
    return sign;
}

bool blockpage_says(core_str_t words) {
    size_t place = 0;
    while (place < words.len) {
        words_sign sign = words_at(words, place);
        if (sign.kind >= WORDS_SEEN) return true;
        place += sign.bytes.len;
    }
    return false;
}

void blockpage_clean(core_buf_t *out, core_str_t words, size_t most) {
    core_str_t more = core_str_from_cstr("\u2026");
    size_t from = core_buf_len(out);
    size_t cut = from;
    bool space = false;
    for (size_t place = 0; place < words.len && core_buf_len(out) - from <= most;) {
        words_sign sign = words_at(words, place);
        place += sign.bytes.len;
        space = space || sign.kind == WORDS_SPACE;
        if (sign.kind < WORDS_SEEN) continue;
        if (space && core_buf_len(out) > from) core_buf_put_char(out, ' ');
        space = false;
        core_buf_put_str(out, sign.kind == WORDS_BROKEN ? core_str_from_cstr("?") : sign.bytes);
        if (core_buf_len(out) - from + more.len <= most) cut = core_buf_len(out);
    }
    if (core_buf_len(out) - from <= most) return;
    core_buf_truncate(out, cut);
    core_buf_put_str(out, more);
}
