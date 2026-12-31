#include <stddef.h>
#include <stdint.h>
#include <string.h>

#include "lib/fmt/jutf8/jutf8.h"
#include "systems/posting/editorial/text_look/text_look.h"

int LLVMFuzzerTestOneInput(const uint8_t *data, size_t size);

enum { TEXT_LOOK_FUZZ_TEXT = 512, TEXT_LOOK_FUZZ_SAY = 512, TEXT_LOOK_FUZZ_LINE_OF_A_PAGE = 320 };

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
        text_look_fuzz_must(hit->kind >= TEXT_LOOK_LINK && hit->kind <= TEXT_LOOK_DASH);
        text_look_fuzz_must(hit->length > 0u && hit->offset <= valid_end);
        text_look_fuzz_must(hit->length <= valid_end - hit->offset);
        if (idx > 0u && hit->kind == out->finds[idx - 1u].kind) text_look_fuzz_must(hit->offset >= prev_end);
        text_look_fuzz_must(text_look_fuzz_boundary(bytes, valid_end, hit->offset));
        text_look_fuzz_must(text_look_fuzz_boundary(bytes, valid_end, hit->offset + hit->length));
        text_look_say(hit, (core_str_t){(const char *)bytes, size}, &buf);
        text_look_fuzz_must(!buf.overflow);
        prev_end = hit->offset + hit->length;
    }
}

int LLVMFuzzerTestOneInput(const uint8_t *data, size_t size) {
    static uint8_t raw[TEXT_LOOK_FUZZ_TEXT];
    static char line[TEXT_LOOK_FUZZ_LINE_OF_A_PAGE];
    static text_look_out out;
    text_look_ask ask = {0};
    posting_view_buf sum = {.data = line, .cap = sizeof line};
    posting_view_buf dashes = {.data = line, .cap = sizeof line};
    if (size > sizeof raw) return 0;
    if (size > 0u) memcpy(raw, data, size);
    ask.text = (core_str_t){(const char *)raw, size};
    text_look_find(&ask, &out);
    text_look_fuzz_check_finds(raw, size, &out);
    text_look_say_sum(&out, &sum);
    text_look_fuzz_must(!sum.overflow);
    text_look_say_dashes(&out, ask.text, &dashes);
    text_look_fuzz_must(!dashes.overflow);
    return 0;
}
