#include <stdlib.h>
#include <string.h>

#include "lib/base/core/arena.h"
#include "systems/posting/editorial/posting_fields/posting_fields.h"

int LLVMFuzzerTestOneInput(const uint8_t *data, size_t size);

static _Alignas(16) unsigned char fields_fuzz_memory[262144];
static char fields_fuzz_images[EDITORIAL_IMAGES_BYTES];

static void fields_fuzz_require(bool holds) {
    if (!holds) {
        abort();
    }
}

static void fields_fuzz_hex(core_str_t text) {
    uint8_t value[EDITORIAL_ID_BYTES];
    char written[EDITORIAL_ID_BYTES * 2u];
    if (posting_fields_parse_hex(text, value, sizeof value)) {
        posting_fields_format_hex(value, sizeof value, written);
        fields_fuzz_require(text.len == sizeof written && memcmp(written, text.ptr, sizeof written) == 0);
    }
}

static void fields_fuzz_pictures(core_str_t text) {
    core_arena_t arena;
    const json_value_t *root = NULL;
    size_t offset = 0;
    uint8_t count = 0;
    uint8_t reason = 0;
    fields_fuzz_require(core_arena_init(&arena, fields_fuzz_memory, sizeof fields_fuzz_memory));
    if (json_parse(&arena, text, NULL, (json_output_t){&root, &offset}) != JSON_OK) {
        return;
    }
    if (posting_fields_parse_images(root, fields_fuzz_images, &count, &reason)) {
        fields_fuzz_require(count <= EDITORIAL_IMAGES_MAX && reason == 0);
        return;
    }
    fields_fuzz_require(reason != 0);
}

int LLVMFuzzerTestOneInput(const uint8_t *data, size_t size) {
    char text[256];
    size_t len = size < sizeof text ? size : sizeof text;
    if (len > 0) {
        memcpy(text, data, len);
    }
    fields_fuzz_hex((core_str_t){text, len});
    fields_fuzz_pictures((core_str_t){text, len});
    return 0;
}
