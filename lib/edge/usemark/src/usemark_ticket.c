#include <stdbool.h>
#include <stddef.h>
#include <string.h>

#include "lib/edge/usemark/usemark.h"
#include "lib/fmt/hmac/hmac.h"

enum {
    CLASS_PLACE = 1,
    ROLE_PLACE = 2,
    SORT_PLACE = 3,
    APPLICATION_PLACE = 4,
    DAY_PLACE = 8,
    MARK_PLACE = 12,
    BUILD_PLACE = MARK_PLACE + USEMARK_MARK_BYTES,
    SEAL_PLACE = 24
};

enum {
    MARKED_CLASS_PLACE = 4,
    MARKED_APPLICATION_PLACE = 5,
    MARKED_DAY_PLACE = 9,
    MARKED_PERSON_PLACE = 13,
    MARKED_BYTES = 17
};

enum { SUM_BYTES = 32, NUMBER_BYTES = 4, BYTE_BITS = 8, LOW_BYTE = 0xFF, DIGITS = 16, DIGIT_BITS = 4 };

static const char digit_signs[] = "0123456789abcdef";
static const char mark_word[] = "mark";

_Static_assert(SEAL_PLACE + USEMARK_SEAL_BYTES == USEMARK_TICKET_BYTES, "the seal ends the ticket");
_Static_assert(BUILD_PLACE + NUMBER_BYTES == SEAL_PLACE, "the build ends where the seal begins");
_Static_assert((int)MARKED_BYTES != (int)SEAL_PLACE, "what is marked is never as long as what is sealed");

static void number_put(uint8_t *bytes, uint32_t number) {
    for (uint32_t index = 0; index < NUMBER_BYTES; index++) bytes[index] = (number >> (index * BYTE_BITS)) & LOW_BYTE;
}

static uint32_t number_of(const uint8_t *bytes) {
    uint32_t number = 0;
    for (uint32_t index = 0; index < NUMBER_BYTES; index++) {
        uint32_t byte = bytes[index];
        number |= byte << (index * BYTE_BITS);
    }
    return number;
}

static bool all_zero(const uint8_t *bytes, size_t length) {
    uint32_t seen = 0;
    for (size_t index = 0; index < length; index++) seen |= bytes[index];
    return seen == 0;
}

static bool summed(const uint8_t *key, const uint8_t *message, size_t length, uint8_t sum[SUM_BYTES]) {
    return !all_zero(key, USEMARK_KEY_BYTES) && hmac_sha256(key, USEMARK_KEY_BYTES, message, length, sum);
}

static bool same_seal(const uint8_t *left, const uint8_t *right) {
    uint32_t difference = 0;
    for (size_t index = 0; index < USEMARK_SEAL_BYTES; index++) {
        uint32_t byte = left[index];
        byte ^= right[index];
        difference |= byte;
    }
    return difference == 0;
}

static bool class_and_sort_known(uint8_t person_class, uint8_t sort) {
    if (person_class != USEMARK_STAFF && person_class != USEMARK_GUEST) return false;
    return sort == USEMARK_USE || sort == USEMARK_TAPS;
}

static bool mark_put(const uint8_t *key, const usemark_wish *wish, uint8_t *mark) {
    uint8_t message[MARKED_BYTES];
    uint8_t sum[SUM_BYTES];
    memcpy(message, mark_word, sizeof mark_word - 1u);
    message[MARKED_CLASS_PLACE] = wish->person_class;
    number_put(message + MARKED_APPLICATION_PLACE, wish->application);
    number_put(message + MARKED_DAY_PLACE, wish->day);
    number_put(message + MARKED_PERSON_PLACE, wish->person);
    if (!summed(key, message, sizeof message, sum)) return false;
    memcpy(mark, sum, USEMARK_MARK_BYTES);
    return true;
}

static usemark_answer ticket_filled(const uint8_t *key, const usemark_wish *wish, uint8_t bytes[USEMARK_TICKET_BYTES]) {
    uint8_t sum[SUM_BYTES];
    if (wish->word != USEMARK_ON) return USEMARK_NOT_ON;
    if (wish->person == 0 || !class_and_sort_known(wish->person_class, wish->sort)) return USEMARK_BAD_FIELD;
    bytes[0] = USEMARK_VERSION;
    bytes[CLASS_PLACE] = wish->person_class;
    bytes[ROLE_PLACE] = wish->role;
    bytes[SORT_PLACE] = wish->sort;
    number_put(bytes + APPLICATION_PLACE, wish->application);
    number_put(bytes + DAY_PLACE, wish->day);
    number_put(bytes + BUILD_PLACE, wish->build);
    if (wish->sort == USEMARK_USE && !mark_put(key, wish, bytes + MARK_PLACE)) return USEMARK_NO_KEY;
    if (!summed(key, bytes, SEAL_PLACE, sum)) return USEMARK_NO_KEY;
    memcpy(bytes + SEAL_PLACE, sum, USEMARK_SEAL_BYTES);
    return USEMARK_OK;
}

static void signs_put(const uint8_t bytes[USEMARK_TICKET_BYTES], char text[USEMARK_TICKET_SIGNS]) {
    for (size_t index = 0; index < USEMARK_TICKET_BYTES; index++) {
        text[2u * index] = digit_signs[bytes[index] / DIGITS];
        text[2u * index + 1u] = digit_signs[bytes[index] % DIGITS];
    }
}

static uint32_t digit_of(char sign) {
    uint32_t digit = 0;
    while (digit < DIGITS && digit_signs[digit] != sign) digit++;
    return digit;
}

static bool signs_read(core_str_t text, uint8_t bytes[USEMARK_TICKET_BYTES]) {
    if (text.len != USEMARK_TICKET_SIGNS) return false;
    for (size_t index = 0; index < USEMARK_TICKET_BYTES; index++) {
        uint32_t high = digit_of(text.ptr[2u * index]);
        uint32_t low = digit_of(text.ptr[2u * index + 1u]);
        if (high == DIGITS || low == DIGITS) return false;
        bytes[index] = ((high << DIGIT_BITS) | low) & LOW_BYTE;
    }
    return true;
}

static bool sealed_fields_known(const uint8_t bytes[USEMARK_TICKET_BYTES]) {
    if (bytes[0] != USEMARK_VERSION || !class_and_sort_known(bytes[CLASS_PLACE], bytes[SORT_PLACE])) return false;
    return bytes[SORT_PLACE] == USEMARK_USE || all_zero(bytes + MARK_PLACE, USEMARK_MARK_BYTES);
}

static usemark_answer ticket_checked(const uint8_t *key, core_str_t text, uint8_t bytes[USEMARK_TICKET_BYTES]) {
    uint8_t sum[SUM_BYTES];
    if (!signs_read(text, bytes)) return USEMARK_BAD_SHAPE;
    if (!summed(key, bytes, SEAL_PLACE, sum)) return USEMARK_NO_KEY;
    if (!same_seal(bytes + SEAL_PLACE, sum)) return USEMARK_BAD_SEAL;
    return sealed_fields_known(bytes) ? USEMARK_OK : USEMARK_BAD_FIELD;
}

usemark_answer usemark_ticket(const uint8_t key[USEMARK_KEY_BYTES], const usemark_wish *wish, char text[USEMARK_TICKET_SIGNS]) {
    uint8_t bytes[USEMARK_TICKET_BYTES] = {0};
    usemark_answer answer = ticket_filled(key, wish, bytes);
    memset(text, 0, USEMARK_TICKET_SIGNS);
    if (answer == USEMARK_OK) signs_put(bytes, text);
    return answer;
}

usemark_answer usemark_open(const uint8_t key[USEMARK_KEY_BYTES], core_str_t text, usemark_fields *fields) {
    uint8_t bytes[USEMARK_TICKET_BYTES];
    usemark_answer answer = ticket_checked(key, text, bytes);
    *fields = (usemark_fields){0};
    if (answer != USEMARK_OK) return answer;
    fields->application = number_of(bytes + APPLICATION_PLACE);
    fields->day = number_of(bytes + DAY_PLACE);
    fields->build = number_of(bytes + BUILD_PLACE);
    fields->person_class = bytes[CLASS_PLACE];
    fields->role = bytes[ROLE_PLACE];
    fields->sort = bytes[SORT_PLACE];
    memcpy(fields->mark, bytes + MARK_PLACE, USEMARK_MARK_BYTES);
    return USEMARK_OK;
}
