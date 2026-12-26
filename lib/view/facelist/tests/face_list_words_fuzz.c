#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>
#include <stdlib.h>

#include "lib/base/core/buf.h"
#include "lib/fmt/jutf8/jutf8.h"
#include "lib/view/facelist/face_list_words.h"

enum { FUZZ_OUT_BYTES = 512, FUZZ_CTRL_LIMIT = 0x20, FUZZ_DELETE = 0x7F };

static const char *const fuzz_ask = "To add to {thing}, ask Claude: \"Add 40 euro for ice to {thing}.\"";
static const char *const fuzz_without = "To add to a night, ask Claude: \"Add 40 euro for ice to a night.\"";
static const char *const fuzz_prefix = "To add to ";
static const char *const fuzz_suffix = ".\"";
static const char *const fuzz_ellipsis = "\xE2\x80\xA6";
static char fuzz_storage[FUZZ_OUT_BYTES];

int LLVMFuzzerTestOneInput(const uint8_t *data, size_t size);

static void face_list_words_fuzz_require(bool holds) {
    if (!holds) {
        abort();
    }
}

static size_t face_list_words_fuzz_check_bytes(core_str_t text) {
    const unsigned char *bytes = (const unsigned char *)text.ptr;
    size_t place = 0;
    size_t quotes = 0;
    while (place < text.len) {
        size_t taken = json_utf8_seq_len(bytes + place, text.len - place);
        face_list_words_fuzz_require(taken > 0);
        unsigned char first = bytes[place];
        face_list_words_fuzz_require(first >= FUZZ_CTRL_LIMIT && first != FUZZ_DELETE);
        face_list_words_fuzz_require(first != '{' && first != '}');
        if (first == '"') {
            quotes++;
        }
        if (taken > 1 && json_utf8_hidden(bytes + place, taken)) {
            face_list_words_fuzz_require(json_utf8_in_emoji(bytes, text.len, place));
        }
        place += taken;
    }
    return quotes;
}

static bool face_list_words_fuzz_ends_with(core_str_t text, core_str_t suffix) {
    if (text.len < suffix.len) {
        return false;
    }
    core_str_t tail = {.ptr = text.ptr + text.len - suffix.len, .len = suffix.len};
    return core_str_eq(tail, suffix);
}

int LLVMFuzzerTestOneInput(const uint8_t *data, size_t size) {
    core_buf_t out;
    face_list_words_fuzz_require(core_buf_init(&out, fuzz_storage, sizeof fuzz_storage));
    face_list_foot foot = {
        .ask = core_str_from_cstr(fuzz_ask),
        .without = core_str_from_cstr(fuzz_without),
        .thing = {.ptr = (const char *)data, .len = size}
    };
    face_list_words_fuzz_require(face_list_foot_write(&foot, &out));
    core_str_t result = core_buf_str(&out);
    size_t quotes = face_list_words_fuzz_check_bytes(result);
    face_list_words_fuzz_require(quotes == 2);
    face_list_words_fuzz_require(core_str_starts_with(result, core_str_from_cstr(fuzz_prefix)));
    face_list_words_fuzz_require(face_list_words_fuzz_ends_with(result, core_str_from_cstr(fuzz_suffix)));
    face_list_words_fuzz_require(core_str_find(result, core_str_from_cstr(fuzz_ellipsis)) == CORE_NPOS);
    return 0;
}
