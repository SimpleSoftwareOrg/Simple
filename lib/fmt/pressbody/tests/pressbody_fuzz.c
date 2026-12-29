#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "lib/fmt/pressbody/pressbody.h"

static pressbody first;
static pressbody second;
static char written[1280];

static void pressbody_fuzz_hex(const uint8_t *bytes, size_t len, char *hex) {
    static const char digits[] = "0123456789abcdef";
    for (size_t index = 0; index < len; index++) {
        hex[index * 2u] = digits[bytes[index] / 16u];
        hex[index * 2u + 1u] = digits[bytes[index] % 16u];
    }
    hex[len * 2u] = 0;
}

static size_t pressbody_fuzz_write(const pressbody *body, char *out, size_t cap) {
    static const char *const keys[] = {"yes", "no", "next"};
    char hex[PRESSBODY_NUMBER_HEX + 1];
    char mark[PRESSBODY_WHO_HEX + 1];
    char tail[PRESSBODY_WHO_HEX + 16] = "}";
    int32_t count;
    pressbody_fuzz_hex(body->number, PRESSBODY_NUMBER_BYTES, hex);
    pressbody_fuzz_hex(body->who, PRESSBODY_WHO_BYTES, mark);
    if (body->has_who != 0) (void)snprintf(tail, sizeof tail, ",\"who\":\"%s\"}", mark);
    if (body->form == PRESSBODY_TAP) {
        count = snprintf(out, cap, "{\"tap\":\"%.*s\",\"thing\":\"%.*s\",\"seen\":\"%.*s\",\"number\":\"%s\"%s",
                         body->tap_len, body->tap, body->thing_len, body->thing, body->seen_len, body->seen, hex, tail);
    } else if (body->form == PRESSBODY_FILLED) {
        count = snprintf(out, cap, "{\"tap\":\"%.*s\",\"fields\":%.*s,\"number\":\"%s\"%s", body->tap_len, body->tap, body->fields_len,
                         body->fields, hex, tail);
    } else {
        count = snprintf(out, cap, "{\"%s\":\"%s\"%s", keys[body->form - PRESSBODY_YES], hex, tail);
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
    if (len == 0) {
        if (memchr(first.fields, 0, first.fields_len) != NULL) return 0;
        abort();
    }
    memcpy(&written_bytes, &text, sizeof written_bytes);
    if (!pressbody_parse(written_bytes, len, &second)) abort();
    if (memcmp(&first, &second, sizeof first) != 0) abort();
    return 0;
}
