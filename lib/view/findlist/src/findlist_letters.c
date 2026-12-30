#include "lib/fmt/jutf8/jutf8.h"
#include "lib/view/findlist/src/findlist_internal.h"

enum {
    LETTERS_CASE_GAP = 0x20,
    LETTERS_LATIN_FIRST = 0xC0,
    LETTERS_LATIN_LAST = 0x17F,
    LETTERS_SHARP = 0xDF,
    LETTERS_SHARP_CAPITAL = 0x1E9E,
    LETTERS_CYRILLIC_FIRST = 0x400,
    LETTERS_CYRILLIC_CAPITAL = 0x410,
    LETTERS_CYRILLIC_SMALL = 0x430,
    LETTERS_CYRILLIC_GAP = 0x50,
    LETTERS_BROKEN = 0xFFFD,
    LETTERS_LEAD_BITS = UTF8_ONE_BYTE_LIMIT - 1
};

typedef struct letters_range {
    uint32_t first;
    uint32_t last;
    uint32_t becomes;
} letters_range;

static const uint8_t letters_latin[] = "aaaaaaAceeeeiiiidnooooo ouuuuyTS"
                                    "aaaaaaAceeeeiiiidnooooo ouuuuyTy"
                                    "aaaaaaccccccccddddeeeeeeeeeegggggggghhhhiiiiiiiiiiIIjjkkkllllllllll"
                                    "nnnnnnnnnooooooOOrrrrrrssssssssttttttuuuuuuuuuuuuwwyyyzzzzzzs";

static const uint8_t letters_pairs[][2] = {{'A', 'e'}, {'I', 'j'}, {'O', 'e'}, {'S', 's'}, {'T', 'h'}};

static const letters_range letters_ranges[] = {
    {0x218, 0x219, 's'},        {0x21A, 0x21B, 't'},     {0x300, 0x36F, FINDLIST_END},      {0x439, 0x439, 0x438},
    {0x450, 0x451, 0x435},      {0x453, 0x453, 0x433},   {0x457, 0x457, 0x456},             {0x45C, 0x45C, 0x43A},
    {0x45D, 0x45D, 0x438},      {0x45E, 0x45E, 0x443},   {0x2000, 0x2BFF, FINDLIST_SPACE},  {0x3000, 0x303F, FINDLIST_SPACE},
    {0x1F000, 0x1FAFF, FINDLIST_SPACE}};

enum { LETTERS_PAIRS = sizeof letters_pairs / sizeof letters_pairs[0], LETTERS_RANGES = sizeof letters_ranges / sizeof letters_ranges[0] };

static uint32_t letters_ascii(uint32_t point) {
    if (point >= 'A' && point <= 'Z') return point + LETTERS_CASE_GAP;
    if (point >= 'a' && point <= 'z') return point;
    return point >= '0' && point <= '9' ? point : (uint32_t)FINDLIST_SPACE;
}

static uint32_t letters_of_latin(findlist_letters *letters, uint32_t point) {
    uint32_t base = letters_latin[point - LETTERS_LATIN_FIRST];
    for (uint32_t index = 0; index < LETTERS_PAIRS; index++) {
        if (letters_pairs[index][0] == base) letters->second = letters_pairs[index][1];
    }
    return base | LETTERS_CASE_GAP;
}

static uint32_t letters_small(uint32_t point) {
    if (point < LETTERS_CYRILLIC_FIRST || point >= LETTERS_CYRILLIC_SMALL) return point;
    return point + (point < LETTERS_CYRILLIC_CAPITAL ? LETTERS_CYRILLIC_GAP : LETTERS_CASE_GAP);
}

static uint32_t letters_other(uint32_t point) {
    uint32_t small = letters_small(point);
    for (uint32_t index = 0; index < LETTERS_RANGES && small >= letters_ranges[index].first; index++) {
        if (small <= letters_ranges[index].last) return letters_ranges[index].becomes;
    }
    return small;
}

static uint32_t letters_fold(findlist_letters *letters, uint32_t point) {
    if (point < LETTERS_LATIN_FIRST) return FINDLIST_SPACE;
    if (point == LETTERS_SHARP_CAPITAL) return letters_of_latin(letters, LETTERS_SHARP);
    return point <= LETTERS_LATIN_LAST ? letters_of_latin(letters, point) : letters_other(point);
}

static uint32_t letters_point(const unsigned char *bytes, size_t length) {
    uint32_t point = bytes[0] & (LETTERS_LEAD_BITS >> length);
    for (size_t index = 1; index < length; index++) point = point << UTF8_CONTINUATION_BITS | (bytes[index] & UTF8_CONTINUATION_MASK);
    return point;
}

static uint32_t letters_read(findlist_letters *letters) {
    const unsigned char *bytes = (const unsigned char *)letters->text.ptr + letters->offset;
    if (bytes[0] < UTF8_ONE_BYTE_LIMIT) {
        letters->offset++;
        return letters_ascii(bytes[0]);
    }
    size_t length = json_utf8_seq_len(bytes, letters->text.len - letters->offset);
    letters->offset += length == 0 ? 1 : length;
    if (length == 0) return LETTERS_BROKEN;
    if (json_utf8_hidden(bytes, length)) return FINDLIST_END;
    return letters_fold(letters, letters_point(bytes, length));
}

void findlist_step(findlist_letters *letters) {
    letters->letter = letters->second;
    letters->second = FINDLIST_END;
    while (letters->letter == FINDLIST_END && letters->offset < letters->text.len) letters->letter = letters_read(letters);
}

findlist_letters findlist_open(core_str_t text) {
    findlist_letters letters = {.text = text};
    findlist_step(&letters);
    return letters;
}
