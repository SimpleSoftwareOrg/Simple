#include "lib/fmt/jutf8/jutf8.h"
#include "lib/view/pagelook/src/pagelook_clean.h"
#include "lib/view/pagelook/src/pagelook_internal.h"

enum { PLAIN_CONTROL_LAST = 0x1F, PLAIN_DELETE = 0x7F, PLAIN_MORE_BYTES = 3 };

static const char plain_more[] = "\xE2\x80\xA6";

static bool plain_seen(core_str_t text, size_t place, size_t length) {
    const unsigned char *bytes = (const unsigned char *)text.ptr;
    return !json_utf8_hidden(bytes + place, length) || json_utf8_in_emoji(bytes, text.len, place);
}

static void plain_put(core_buf_t *out, core_str_t sign) {
    unsigned char first = (unsigned char)sign.ptr[0];
    if (first <= PLAIN_CONTROL_LAST || first == PLAIN_DELETE) {
        core_buf_put_char(out, ' ');
    } else {
        core_buf_put_str(out, sign);
    }
}

core_str_t pagelook_clean(char *words, size_t capacity, core_str_t text) {
    core_buf_t out;
    size_t place = 0;
    if (!core_buf_init(&out, words, capacity)) return (core_str_t){0};
    while (place < text.len) {
        size_t length = json_utf8_seq_len((const unsigned char *)text.ptr + place, text.len - place);
        if (length == 0) return (core_str_t){0};
        if (core_buf_len(&out) + length + PLAIN_MORE_BYTES >= capacity) {
            core_buf_put_str(&out, core_str_from_cstr(plain_more));
            break;
        }
        if (plain_seen(text, place, length)) plain_put(&out, (core_str_t){text.ptr + place, length});
        place += length;
    }
    return core_buf_str(&out);
}

core_str_t pagelook_plain(void *context, uint8_t kind, core_str_t text) {
    pagelook *look = context;
    (void)kind;
    return pagelook_clean(look->words, sizeof look->words, text);
}
