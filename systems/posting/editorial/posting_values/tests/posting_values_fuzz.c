#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>
#include <stdlib.h>
#include <string.h>

#include "systems/posting/editorial/posting_values/posting_values.h"

int LLVMFuzzerTestOneInput(const uint8_t *data, size_t size);

static void posting_values_fuzz_require(bool holds) {
    if (!holds) abort();
}

static void posting_values_fuzz_range(bool holds, size_t len, size_t low, size_t high) {
    if (!holds) return;
    posting_values_fuzz_require(len >= low);
    posting_values_fuzz_require(len <= high);
}

static void posting_values_fuzz_checks(core_str_t text) {
    uint8_t out[EDITORIAL_ID_BYTES] = {0};
    uint8_t digest[EDITORIAL_HASH_BYTES] = {0};
    bool name_ok = posting_values_valid_name(text);
    bool lang_ok = posting_values_valid_lang(text);
    bool url_ok = posting_values_valid_https_url(text);
    bool route_ok = posting_values_valid_route_val(text);
    bool term_ok = posting_values_valid_term_text(text);
    bool hex_ok = posting_values_parse_hex_id(text, out);
    posting_values_fuzz_range(name_ok, text.len, 1u, 32u);
    posting_values_fuzz_range(lang_ok, text.len, 2u, 2u);
    posting_values_fuzz_range(url_ok, text.len, 9u, 256u);
    posting_values_fuzz_range(route_ok, text.len, 1u, 64u);
    posting_values_fuzz_range(term_ok, text.len, 1u, 64u);
    posting_values_fuzz_range(hex_ok, text.len, 32u, 32u);
    posting_values_hash_bytes(text.ptr, text.len, digest);
    posting_values_fuzz_require(!posting_values_all_zero(digest, sizeof digest));
}

int LLVMFuzzerTestOneInput(const uint8_t *data, size_t size) {
    char storage[256];
    size_t bound = size < sizeof storage ? size : sizeof storage;
    core_str_t text;
    memcpy(storage, data, bound);
    text = (core_str_t){.ptr = storage, .len = bound};
    posting_values_fuzz_checks(text);
    return 0;
}
