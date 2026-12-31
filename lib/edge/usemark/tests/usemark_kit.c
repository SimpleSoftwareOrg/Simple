#include "lib/edge/usemark/tests/usemark_kit.h"

#include <string.h>

#include "lib/fmt/hmac/hmac.h"

enum { SUM_BYTES = 32, DIGIT_BITS = 4, LOW_DIGIT = 0xF, LETTERS_FROM = 10, LOW_BYTE = 0xFF, GARBAGE = 0xA5 };

const uint8_t usemark_kit_key[USEMARK_KEY_BYTES] = {1,  2,  3,  4,  5,  6,  7,  8,  9,  10, 11, 12, 13, 14, 15, 16,
                                                    17, 18, 19, 20, 21, 22, 23, 24, 25, 26, 27, 28, 29, 30, 31, 32};
const uint8_t usemark_kit_next_key[USEMARK_KEY_BYTES] = "another invented key, 32 bytes.";
const uint8_t usemark_kit_zero_key[USEMARK_KEY_BYTES];

usemark_wish usemark_kit_wish(void) {
    return (usemark_wish){.person = 7, .application = 3, .day = 20811, .build = 41, .person_class = USEMARK_STAFF, .role = 2,
                          .sort = USEMARK_USE, .word = USEMARK_ON};
}

usemark_wish usemark_kit_wish_for_taps(void) {
    usemark_wish wish = usemark_kit_wish();
    wish.sort = USEMARK_TAPS;
    return wish;
}

bool usemark_kit_all_bytes(const void *bytes, size_t length, uint8_t value) {
    const uint8_t *cursor = bytes;
    for (size_t index = 0; index < length; index++) {
        if (cursor[index] != value) return false;
    }
    return true;
}

static char sign_of(uint32_t digit) {
    static const char signs[] = "0123456789abcdef";
    return signs[digit & LOW_DIGIT];
}

static uint32_t digit_of(char sign) {
    uint32_t code = (unsigned char)sign;
    return code >= 'a' ? code - 'a' + LETTERS_FROM : code - '0';
}

void usemark_kit_write(usemark_kit_paper *paper) {
    for (size_t index = 0; index < USEMARK_TICKET_BYTES; index++) {
        uint32_t byte = paper->bytes[index];
        paper->text[2u * index] = sign_of(byte >> DIGIT_BITS);
        paper->text[2u * index + 1u] = sign_of(byte);
    }
}

bool usemark_kit_seal(const uint8_t *key, usemark_kit_paper *paper) {
    uint8_t sum[SUM_BYTES] = {0};
    bool summed = hmac_sha256((hmac_bytes_t){key, USEMARK_KEY_BYTES},
                              (hmac_bytes_t){paper->bytes, USEMARK_KIT_SEALED_BYTES}, sum);
    memcpy(paper->bytes + USEMARK_KIT_SEALED_BYTES, sum, USEMARK_SEAL_BYTES);
    usemark_kit_write(paper);
    return summed;
}

bool usemark_kit_made(const uint8_t *key, const usemark_wish *wish, usemark_kit_paper *paper) {
    memset(paper, GARBAGE, sizeof *paper);
    if (usemark_ticket(key, wish, paper->text) != USEMARK_OK) return false;
    for (size_t index = 0; index < USEMARK_TICKET_BYTES; index++) {
        uint32_t high = digit_of(paper->text[2u * index]);
        uint32_t low = digit_of(paper->text[2u * index + 1u]);
        paper->bytes[index] = ((high << DIGIT_BITS) | low) & LOW_BYTE;
    }
    return true;
}

usemark_answer usemark_kit_read(const uint8_t *key, const usemark_kit_paper *paper, usemark_fields *fields) {
    memset(fields, GARBAGE, sizeof *fields);
    return usemark_open(key, (core_str_t){paper->text, sizeof paper->text}, fields);
}
