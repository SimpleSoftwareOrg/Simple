#include "lib/mod/resilience/catalog/src/resilience_set.h"

#include <stdint.h>
#include <string.h>

static bool is_letter(uint8_t sign) {
    return sign >= 'a' && sign <= 'z';
}

static bool goes_on(uint8_t sign) {
    return is_letter(sign) || (sign >= '0' && sign <= '9') || sign == '-';
}

bool resilience_set_named(const char set[RESILIENCE_SET_BYTES]) {
    for (uint32_t index = 0; index < RESILIENCE_SET_BYTES; index++) {
        if (set[index] != 0) return true;
    }
    return false;
}

bool resilience_set_sound(const char set[RESILIENCE_SET_BYTES]) {
    uint8_t signs[RESILIENCE_SET_BYTES];
    uint32_t length = 1;
    memcpy(signs, set, sizeof signs);
    if (!is_letter(signs[0])) return false;
    while (length < RESILIENCE_SET_BYTES && goes_on(signs[length])) length++;
    while (length < RESILIENCE_SET_BYTES && signs[length] == 0) length++;
    return length == RESILIENCE_SET_BYTES;
}
