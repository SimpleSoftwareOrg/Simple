#include <stddef.h>
#include <stdint.h>
#include <string.h>

#include "lib/fmt/jutf8/jutf8.h"
#include "systems/posting/editorial/text_look/text_look.h"

int LLVMFuzzerTestOneInput(const uint8_t *data, size_t size);

enum { TEXT_LOOK_FUZZ_TEXT = 512, TEXT_LOOK_FUZZ_SAY = 512 };

static void text_look_fuzz_must(bool holds) {
    if (!holds) __builtin_trap();
}

static bool text_look_fuzz_boundary(const uint8_t *bytes, size_t len, size_t pos) {
    size_t cur = 0u;
    if (pos == 0u || pos == len) return true;
    while (cur < pos) {
        size_t width = json_utf8_seq_len(bytes + cur, len - cur);
        if (width == 0u) return false;
        cur += width;
    }
    return cur == pos;
}

static size_t text_look_fuzz_valid_end(const uint8_t *bytes, size_t len) {
    size_t cur = 0u;
    while (cur < len) {
        size_t width = json_utf8_seq_len(bytes + cur, len - cur);
        if (width == 0u) return cur;
        cur += width;
    }
    return len;
}

static void text_look_fuzz_check_finds(const uint8_t *bytes, size_t size, const text_look_out *out) {
    static char say_buf[TEXT_LOOK_FUZZ_SAY];
    size_t valid_end = text_look_fuzz_valid_end(bytes, size);
    size_t prev_end = 0u;
    text_look_fuzz_must(out->is_broken == (valid_end < size ? 1u : 0u));
    text_look_fuzz_must(out->find_count <= TEXT_LOOK_FINDS_MAX);
    for (size_t idx = 0u; idx < out->find_count; idx++) {
        const text_look_hit *hit = &out->finds[idx];
        posting_view_buf buf = {.data = say_buf, .cap = sizeof say_buf};
        text_look_fuzz_must(hit->kind >= TEXT_LOOK_LINK && hit->kind <= TEXT_LOOK_WORD_OFFER);
        text_look_fuzz_must(hit->length > 0u && hit->offset <= valid_end);
        text_look_fuzz_must(hit->length <= valid_end - hit->offset);
        text_look_fuzz_must(hit->offset >= prev_end);
        text_look_fuzz_must(text_look_fuzz_boundary(bytes, valid_end, hit->offset));
        text_look_fuzz_must(text_look_fuzz_boundary(bytes, valid_end, hit->offset + hit->length));
        text_look_say(hit, (core_str_t){(const char *)bytes, size}, &buf);
        text_look_fuzz_must(!buf.overflow);
        prev_end = hit->offset + hit->length;
    }
}

int LLVMFuzzerTestOneInput(const uint8_t *data, size_t size) {
    static uint8_t raw[TEXT_LOOK_FUZZ_TEXT];
    static char sum_buf[128];
    static text_look_out out;
    text_look_word_entry words[2] = {
        {.bytes = "velvet", .length = 6u, .used = 1u},
        {.bytes = "\xD0\xB2\xD0\xB5\xD1\x87\xD0\xB5\xD1\x80", .length = 10u, .used = 1u},
    };
    text_look_ask ask = {.words = words, .word_count = 2u};
    posting_view_buf buf = {.data = sum_buf, .cap = sizeof sum_buf};
    if (size > sizeof raw) return 0;
    if (size > 0u) memcpy(raw, data, size);
    ask.text = (core_str_t){(const char *)raw, size};
    ask.title = core_str_from_cstr("Amber Beats");
    text_look_find(&ask, &out);
    text_look_fuzz_check_finds(raw, size, &out);
    text_look_say_sum(&out, &buf);
    text_look_fuzz_must(!buf.overflow);
    return 0;
}
