#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>
#include <stdlib.h>
#include <string.h>

#include "lib/base/core/arena.h"
#include "lib/fmt/jdom/jdom.h"
#include "systems/posting/editorial/named_nights/named_nights.h"

int LLVMFuzzerTestOneInput(const uint8_t *data, size_t size);

static _Alignas(16) unsigned char named_nights_fuzz_memory[262144];
static char named_nights_fuzz_text[4096];
static core_arena_t named_nights_fuzz_arena;
static named_nights named_nights_fuzz_given;

static void named_nights_fuzz_must(bool holds) {
    if (!holds) abort();
}

static bool named_nights_fuzz_twice(const named_nights *given, uint32_t index) {
    for (uint32_t other = 0; other < index; other++) {
        const uint8_t *left = given->fact.event_ids + (size_t)other * POST_NIGHTS_ID_BYTES;
        const uint8_t *right = given->fact.event_ids + (size_t)index * POST_NIGHTS_ID_BYTES;
        if (memcmp(left, right, POST_NIGHTS_ID_BYTES) == 0) return true;
    }
    return false;
}

static void named_nights_fuzz_check(const named_nights *given) {
    named_nights_fuzz_must(given->is_given == 1u);
    named_nights_fuzz_must(given->fact.count <= 8u);
    for (uint32_t index = 0; index < given->fact.count; index++) {
        named_nights_fuzz_must(!named_nights_fuzz_twice(given, index));
    }
    for (uint32_t place = given->fact.count; place < POST_NIGHTS_MOST; place++) {
        for (uint32_t byte = 0; byte < POST_NIGHTS_ID_BYTES; byte++) {
            const uint32_t spot = place * POST_NIGHTS_ID_BYTES + byte;
            named_nights_fuzz_must(given->fact.event_ids[spot] == 0u);
        }
    }
}

int LLVMFuzzerTestOneInput(const uint8_t *data, size_t size) {
    const json_value_t *root = NULL;
    size_t offset = 0;
    size_t length = size < sizeof named_nights_fuzz_text ? size : sizeof named_nights_fuzz_text;
    if (length > 0) memcpy(named_nights_fuzz_text, data, length);
    if (!core_arena_init(&named_nights_fuzz_arena, named_nights_fuzz_memory, sizeof named_nights_fuzz_memory)) return 0;
    if (json_parse(&named_nights_fuzz_arena, (core_str_t){named_nights_fuzz_text, length}, NULL, (json_output_t){&root, &offset}) != JSON_OK) {
        return 0;
    }
    if (named_nights_read(root, &named_nights_fuzz_given)) named_nights_fuzz_check(&named_nights_fuzz_given);
    return 0;
}
