#include "lib/base/core/narrow.h"
#include "lib/base/core/parse.h"
#include "lib/fmt/jutf8/jutf8.h"
#include "lib/view/screentext/screentext.h"

enum { FOLD_LEAD_TWO = 0x1F, FOLD_LEAD_THREE = 0x0F, FOLD_LEAD_FOUR = 0x07, FOLD_NOTHING = 0, FOLD_SIGN = 1, FOLD_LETTER = 0xFF };

typedef enum { FOLD_ONE = 0, FOLD_RUN = 1, FOLD_CYRILLIC = 2 } fold_way;

typedef struct fold_range {
    uint32_t first;
    uint32_t last;
    uint8_t into;
    fold_way way;
} fold_range;

static const fold_range fold_ranges[] = {
    {0x00A0, 0x00A0, ' ', FOLD_ONE},      {0x00A1, 0x00BF, FOLD_SIGN, FOLD_ONE}, {0x0300, 0x036F, FOLD_NOTHING, FOLD_ONE},
    {0x0410, 0x042F, 0, FOLD_CYRILLIC},   {0x0430, 0x044F, 0, FOLD_CYRILLIC},    {0x0455, 0x0455, 's', FOLD_ONE},
    {0x0456, 0x0456, 'i', FOLD_ONE},      {0x0458, 0x0458, 'j', FOLD_ONE},       {0x0660, 0x0669, '0', FOLD_RUN},
    {0x06F0, 0x06F9, '0', FOLD_RUN},      {0x0966, 0x096F, '0', FOLD_RUN},       {0x1680, 0x1680, ' ', FOLD_ONE},
    {0x2000, 0x200A, ' ', FOLD_ONE},      {0x2010, 0x2015, '-', FOLD_ONE},       {0x2024, 0x2024, '.', FOLD_ONE},
    {0x202F, 0x202F, ' ', FOLD_ONE},      {0x2044, 0x2044, '/', FOLD_ONE},       {0x205F, 0x205F, ' ', FOLD_ONE},
    {0x2212, 0x2212, '-', FOLD_ONE},      {0x2215, 0x2215, '/', FOLD_ONE},       {0x2000, 0x2BFF, FOLD_SIGN, FOLD_ONE},
    {0x3000, 0x3000, ' ', FOLD_ONE},      {0x3002, 0x3002, '.', FOLD_ONE},       {0x3001, 0x303F, FOLD_SIGN, FOLD_ONE},
    {0xFF01, 0xFF5E, '!', FOLD_RUN},      {0xFF61, 0xFF61, '.', FOLD_ONE},       {0xFE00, 0xFE6F, FOLD_SIGN, FOLD_ONE},
    {0x1F000, 0x1FAFF, FOLD_SIGN, FOLD_ONE},
};

static const unsigned char fold_cyrillic[] = {'a', 0x81, 0x82, 0x83, 0x84, 'e',  0x86, 0x87, 0x88, 0x89, 'k', 0x8B, 'm',  0x8D, 'o',  0x8F,
                                              'p', 'c',  't',  'y',  0x94, 'x',  0x96, 0x97, 0x98, 0x99, 0x9A, 0x9B, 0x9C, 0x9D, 0x9E, 0x9F};

screentext_letter screentext_letter_at(core_str_t text, size_t place) {
    const unsigned char *bytes = (const unsigned char *)text.ptr + place;
    size_t length = json_utf8_seq_len(bytes, text.len - place);
    if (length <= 1) {
        bool hidden = length == 0 || bytes[0] == CORE_ASCII_DELETE || (bytes[0] < ' ' && bytes[0] != '\n');
        return (screentext_letter){.code = bytes[0], .bytes = 1, .hidden = hidden};
    }
    uint32_t lead = length == UTF8_MULTIBYTE_MIN_LENGTH ? FOLD_LEAD_TWO : length == UTF8_BMP_MAX_LENGTH ? FOLD_LEAD_THREE : FOLD_LEAD_FOUR;
    uint32_t code = bytes[0] & lead;
    for (size_t index = 1; index < length; index++) {
        code = code << UTF8_CONTINUATION_BITS | (bytes[index] & UTF8_CONTINUATION_MASK);
    }
    return (screentext_letter){.code = code, .bytes = length, .hidden = json_utf8_hidden(bytes, length)};
}

static uint8_t fold_code(uint32_t code) {
    if (code < UTF8_ONE_BYTE_LIMIT) return code & INT8_MAX;
    for (size_t index = 0; index < sizeof fold_ranges / sizeof *fold_ranges; index++) {
        const fold_range *range = &fold_ranges[index];
        if (code < range->first || code > range->last) continue;
        if (range->way == FOLD_CYRILLIC) return fold_cyrillic[code - range->first];
        return range->way == FOLD_RUN ? core_at_most_u8(range->into + (code - range->first), FOLD_LETTER) : range->into;
    }
    return FOLD_LETTER;
}

core_str_t screentext_folded(unsigned char *folded_text, size_t capacity, core_str_t text) {
    size_t length = 0;
    for (size_t place = 0; place < text.len && length < capacity;) {
        screentext_letter letter = screentext_letter_at(text, place);
        uint8_t folded = fold_code(letter.code);
        place += letter.bytes;
        if (folded == FOLD_NOTHING) continue;
        folded_text[length] = folded;
        length++;
    }
    return (core_str_t){.ptr = (const char *)folded_text, .len = length};
}
