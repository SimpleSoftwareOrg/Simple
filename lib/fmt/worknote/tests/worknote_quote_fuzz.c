#include <stdlib.h>
#include <string.h>

#include "lib/fmt/jutf8/jutf8.h"
#include "lib/fmt/worknote/worknote.h"

enum { FUZZ_ROOM = 512 };

typedef struct plain_text {
    size_t length;
    char signs[FUZZ_ROOM];
    size_t places[FUZZ_ROOM];
} plain_text;

typedef struct byte_range {
    uint32_t first;
    uint32_t last;
} byte_range;

static const byte_range silent[] = {
    {0xC280, 0xC2BF}, {0xC397, 0xC397}, {0xC3B7, 0xC3B7}, {0xCC80, 0xCDAF},
    {0xE28080, 0xE2AFBF}, {0xE2B880, 0xE380BF}, {0xEE8080, 0xEFA3BF}, {0xEFB880, 0xEFB9AF},
    {0xEFBC80, 0xEFBC8F}, {0xEFBC9A, 0xEFBCA0}, {0xEFBCBB, 0xEFBD80}, {0xEFBD9B, 0xEFBDA5},
    {0xEFBFA0, 0xEFBFBF}, {0xF09F8080, 0xF09FBFBF}, {0xF3A08080, 0xF48FBFBF}};

static plain_text fuzz_source;
static plain_text fuzz_quote;

int LLVMFuzzerTestOneInput(const uint8_t *data, size_t size);

static void require(bool holds) {
    if (!holds) abort();
}

static bool is_one_of(char sign, const char *signs) {
    return sign != '\0' && strchr(signs, sign) != NULL;
}

static bool in_word(char sign) {
    return is_one_of(sign, "abcdefghijklmnopqrstuvwxyzABCDEFGHIJKLMNOPQRSTUVWXYZ0123456789_");
}

static void make_plain(plain_text *into, core_str_t text) {
    into->length = 0;
    for (size_t place = 0; place < text.len; place++) {
        bool blank = is_one_of(text.ptr[place], " \t\n\v\f\r");
        if (blank && into->length > 0 && into->signs[into->length - 1u] == ' ') continue;
        into->signs[into->length] = blank ? ' ' : text.ptr[place];
        into->places[into->length] = place;
        into->length++;
    }
}

static bool is_silent(const unsigned char *bytes, size_t size) {
    uint32_t joined = 0;
    for (size_t index = 0; index < size; index++) joined = joined * 256u + bytes[index];
    for (size_t row = 0; row < sizeof silent / sizeof silent[0]; row++) {
        if (joined >= silent[row].first && joined <= silent[row].last) return true;
    }
    return false;
}

static uint32_t letters_in(const plain_text *text) {
    const unsigned char *bytes = (const unsigned char *)text->signs;
    uint32_t letters = 0;
    size_t size;
    for (size_t index = 0; index < text->length; index += size > 1u ? size : 1u) {
        size = json_utf8_seq_len(bytes + index, text->length - index);
        if (size > 1u ? !is_silent(bytes + index, size) : text->signs[index] != '_' && in_word(text->signs[index])) letters++;
    }
    return letters;
}

static bool is_edge(const plain_text *text, size_t index) {
    return index == 0 || index == text->length || !in_word(text->signs[index - 1u]) || !in_word(text->signs[index]);
}

static size_t plain_place(void) {
    if (letters_in(&fuzz_quote) < 12u) return SIZE_MAX;
    for (size_t index = 0; index + fuzz_quote.length <= fuzz_source.length; index++) {
        if (memcmp(fuzz_source.signs + index, fuzz_quote.signs, fuzz_quote.length) != 0) continue;
        if (is_edge(&fuzz_source, index) && is_edge(&fuzz_source, index + fuzz_quote.length)) return fuzz_source.places[index];
    }
    return SIZE_MAX;
}

static core_str_t cut_quote(core_str_t source, const uint8_t *numbers) {
    size_t begin = source.len == 0 ? 0 : numbers[0] * 2u % source.len;
    size_t most = source.len - begin;
    return (core_str_t){source.ptr + begin, numbers[1] < most ? numbers[1] : most};
}

int LLVMFuzzerTestOneInput(const uint8_t *data, size_t size) {
    core_str_t source;
    core_str_t quote;
    worknote_found found;
    size_t wanted;
    if (size < 2u || size - 2u > FUZZ_ROOM) return 0;
    source = (core_str_t){(const char *)data + 2, size - 2u};
    quote = cut_quote(source, data);
    make_plain(&fuzz_source, source);
    make_plain(&fuzz_quote, core_str_trim(quote));
    wanted = plain_place();
    found = worknote_quote_at(source, quote, SIZE_MAX);
    require(found.truth == (wanted == SIZE_MAX ? WORKNOTE_NOT_THERE : WORKNOTE_ELSEWHERE));
    if (wanted == SIZE_MAX) return 0;
    require(found.place == wanted);
    found = worknote_quote_at(source, quote, wanted);
    require(found.truth == WORKNOTE_THERE && found.place == wanted);
    return 0;
}
