#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>
#include <stdlib.h>
#include <string.h>

#include "lib/fmt/verwire/tests/verwirekit.h"

enum { MOST_BODY = 4096, MOST_MESSAGE = VERWIRE_HEAD_BYTES + MOST_BODY, PLACES = 64, CHOICES = 2, TYPES_TRIED = 11, NUMBERS_TRIED = 3, FITTED = 128 };

static uint8_t fuzz_message[MOST_MESSAGE];
static uint8_t fuzz_again[VERWIRE_MOST_BYTES];

int LLVMFuzzerTestOneInput(const uint8_t *data, size_t size);

static void verwirefuzz_require(bool holds) {
    if (!holds) {
        abort();
    }
}

static verwire_taken verwirefuzz_read(const uint8_t *bytes, size_t length, bool closed) {
    verwire_message message;
    memset(&message, UINT8_MAX, sizeof message);
    verwire_taken taken = verwire_read(bytes, length, closed, &message);
    verwirefuzz_require((taken.state == VERWIRE_ENDED) == (taken.reason != VERWIRE_OK));
    if (taken.state == VERWIRE_READ) {
        verwirefuzz_require(taken.bytes <= length);
        verwirefuzz_require(verwire_write(&message, fuzz_again, sizeof fuzz_again) == taken.bytes);
        verwirefuzz_require(memcmp(fuzz_again, bytes, taken.bytes) == 0);
        return taken;
    }
    verwirefuzz_require(verwirekit_zeros(&message));
    verwirefuzz_require(taken.state == VERWIRE_ENDED ? taken.bytes == 0 : taken.bytes > length && taken.bytes <= VERWIRE_MOST_BYTES);
    return taken;
}

static void verwirefuzz_stream(const uint8_t *data, size_t size) {
    size_t place = 0;
    verwire_taken taken = verwirefuzz_read(data, size, true);
    while (taken.state == VERWIRE_READ) {
        place += taken.bytes;
        taken = verwirefuzz_read(data + place, size - place, true);
    }
    verwirefuzz_require(taken.state == VERWIRE_ENDED || place == size);
}

static uint32_t verwirefuzz_fitted(uint32_t type, uint32_t body) {
    uint32_t fixed = verwirekit_fixed(type);
    bool tailed = type == VERWIRE_HELLO || type == VERWIRE_STEP || type == VERWIRE_ASK || type == VERWIRE_ANSWER;
    return tailed && body > fixed ? body : fixed;
}

static void verwirefuzz_prefixes(const uint8_t *bytes, uint32_t length) {
    for (uint32_t cut = 0; cut < length; cut += length / PLACES + 1) {
        verwirefuzz_require(verwirefuzz_read(bytes, cut, false).state == VERWIRE_MORE);
    }
}

static void verwirefuzz_built(const uint8_t *data, size_t size) {
    uint32_t given = size - CHOICES < MOST_BODY ? (size - CHOICES) & UINT16_MAX : MOST_BODY;
    uint32_t type = data[0] % TYPES_TRIED;
    uint32_t body = data[1] >= FITTED ? verwirefuzz_fitted(type, given) : given;
    verwirekit_head head = {.length = VERWIRE_HEAD_BYTES + body, .type = type & UINT16_MAX, .number = data[1] % NUMBERS_TRIED};
    uint8_t *bytes = fuzz_message + MOST_BODY - body;
    memset(bytes, 0, VERWIRE_HEAD_BYTES + body);
    memcpy(bytes + VERWIRE_HEAD_BYTES, data + CHOICES, given < body ? given : body);
    if (data[1] % 8 == 7 && given >= sizeof head.length) {
        memcpy(&head.length, data + CHOICES, sizeof head.length);
    }
    uint32_t length = verwirekit_seal(bytes, &head, body);
    if (verwirefuzz_read(bytes, length, false).state == VERWIRE_READ) {
        verwirefuzz_prefixes(bytes, head.length);
    }
}

int LLVMFuzzerTestOneInput(const uint8_t *data, size_t size) {
    verwirefuzz_stream(data, size);
    if (size >= CHOICES) {
        verwirefuzz_built(data, size);
    }
    return 0;
}
