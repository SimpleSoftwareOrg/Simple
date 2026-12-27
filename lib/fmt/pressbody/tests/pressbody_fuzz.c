#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "lib/fmt/pressbody/pressbody.h"

static pressbody first;
static pressbody second;
static char written[320];

static size_t pressbody_fuzz_write(const pressbody *body, char *out, size_t cap) {
    static const char digits[] = "0123456789abcdef";
    static const char *const keys[] = {"yes", "no", "next"};
    char hex[PRESSBODY_NUMBER_HEX + 1];
    int32_t count;
    for (size_t index = 0; index < PRESSBODY_NUMBER_BYTES; index++) {
        hex[index * 2u] = digits[body->number[index] / 16u];
        hex[index * 2u + 1u] = digits[body->number[index] % 16u];
    }
    hex[PRESSBODY_NUMBER_HEX] = 0;
    if (body->form == PRESSBODY_TAP) {
        count = snprintf(out, cap, "{\"tap\":\"%.*s\",\"thing\":\"%.*s\",\"seen\":\"%.*s\",\"number\":\"%s\"}",
                         body->tap_len, body->tap, body->thing_len, body->thing, body->seen_len, body->seen, hex);
    } else {
        count = snprintf(out, cap, "{\"%s\":\"%s\"}", keys[body->form - PRESSBODY_YES], hex);
    }
    return count > 0 && (size_t)count < cap ? (size_t)count : 0;
}

int LLVMFuzzerTestOneInput(const uint8_t *data, size_t size);

int LLVMFuzzerTestOneInput(const uint8_t *data, size_t size) {
    const char *text = written;
    const unsigned char *written_bytes = NULL;
    size_t len;
    if (!pressbody_parse(data, size, &first)) return 0;
    len = pressbody_fuzz_write(&first, written, sizeof written);
    if (len == 0) abort();
    memcpy(&written_bytes, &text, sizeof written_bytes);
    if (!pressbody_parse(written_bytes, len, &second)) abort();
    if (memcmp(&first, &second, sizeof first) != 0) abort();
    return 0;
}
