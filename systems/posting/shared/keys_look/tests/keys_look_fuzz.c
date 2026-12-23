#include <stdint.h>
#include <stdlib.h>
#include <string.h>

#include "systems/posting/shared/keys_look/tests/keys_look_kit.h"

enum { KEYS_LOOK_FUZZ_KEYS = 4, KEYS_LOOK_FUZZ_TEXT = 40 };

int LLVMFuzzerTestOneInput(const uint8_t *data, size_t size);

static void keys_look_fuzz_require(bool holds) {
    if (!holds) abort();
}

static core_str_t keys_look_fuzz_text(const uint8_t *data, size_t size, size_t offset) {
    size_t from = offset < size ? offset : size;
    size_t left = size - from;
    return (core_str_t){.ptr = (const char *)data + from, .len = left < KEYS_LOOK_FUZZ_TEXT ? left : KEYS_LOOK_FUZZ_TEXT};
}

static void keys_look_fuzz_key(keys_look_key *key, const uint8_t *data, size_t size, size_t offset) {
    uint8_t flags = offset < size ? data[offset] : 0u;
    *key = keys_look_kit_key(flags, flags % (KEYBOOK_ACCOUNT_STAFF + 1u));
    key->service = keys_look_fuzz_text(data, size, offset + 1u);
    key->title = keys_look_fuzz_text(data, size, offset + 9u);
    key->hint = keys_look_fuzz_text(data, size, offset + 17u);
    key->used_by = keys_look_fuzz_text(data, size, offset + 25u);
    key->set = (flags & 1u) != 0u;
    key->removed = (flags & 2u) != 0u;
    key->has_previous = (flags & 4u) != 0u;
    key->source = (flags >> 3) & 3u;
    key->seconds = (uint64_t)flags * 977777777u * (offset + 1u);
}

int LLVMFuzzerTestOneInput(const uint8_t *data, size_t size) {
    static keys_look_key keys[KEYS_LOOK_FUZZ_KEYS];
    keys_look_ask ask = keys_look_kit_ask(keys, KEYS_LOOK_FUZZ_KEYS);
    for (size_t index = 0; index < KEYS_LOOK_FUZZ_KEYS; index++) {
        keys_look_fuzz_key(&keys[index], data, size, index * 11u);
    }
    ask.email = keys_look_fuzz_text(data, size, 3u);
    ask.run = keys_look_fuzz_text(data, size, 7u);
    ask.again = size % 2u == 1u;
    keys_look_fuzz_require(keys_look_kit_screen(&ask)[0] == '{');
    keys_look_fuzz_require(strstr(keys_look_kit_line(0u), "\"version\":\"1.0\"") != NULL);
    return 0;
}
