#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>
#include <stdlib.h>
#include <string.h>

#include "lib/fmt/personmark/personmark.h"

enum { LETTER_BIT = 0x20 };

static const uint8_t fuzz_key[PERSONMARK_KEY_BYTES] = "an invented key of 32 bytes ...";
static const uint8_t fuzz_other_key[PERSONMARK_KEY_BYTES] = "another invented key, 32 bytes.";
static const uint8_t fuzz_version[PERSONMARK_VERSION_BYTES] = "a version";
static const uint8_t fuzz_other_version[PERSONMARK_VERSION_BYTES] = "b version";

int LLVMFuzzerTestOneInput(const uint8_t *data, size_t size);

static void require(bool holds) {
    if (!holds) abort();
}

static void check_changed(const personmark_keys *keys, const uint8_t *mark, core_str_t address) {
    char copy[PERSONMARK_ADDRESS_MAX];
    core_str_t changed = {copy, address.len};
    memcpy(copy, address.ptr, address.len);
    for (size_t place = 0; place < address.len; place++) {
        bool letter = (copy[place] >= 'A' && copy[place] <= 'Z') || (copy[place] >= 'a' && copy[place] <= 'z');
        if (letter) copy[place] ^= LETTER_BIT;
    }
    require(personmark_is(keys, mark, fuzz_version, changed));
    copy[address.len / 2u] ^= 1;
    require(!personmark_is(keys, mark, fuzz_version, changed));
    changed.len--;
    require(!personmark_is(keys, mark, fuzz_version, changed));
}

int LLVMFuzzerTestOneInput(const uint8_t *data, size_t size) {
    personmark_key first = {fuzz_key, sizeof fuzz_key};
    personmark_key second = {fuzz_other_key, sizeof fuzz_other_key};
    personmark_keys keys = {.current = first, .other = second};
    personmark_keys turned = {.current = second, .other = first};
    uint8_t mark[PERSONMARK_BYTES];
    uint8_t turned_mark[PERSONMARK_BYTES];
    if (size < PERSONMARK_BYTES) return 0;
    core_str_t address = {(const char *)data + PERSONMARK_BYTES, size - PERSONMARK_BYTES};
    bool fits = address.len > 0u && address.len <= PERSONMARK_ADDRESS_MAX;
    require(personmark_make(&keys, fuzz_version, address, mark) == fits);
    require(personmark_make(&turned, fuzz_version, address, turned_mark) == fits);
    require(personmark_is(&keys, mark, fuzz_version, address) == fits);
    require(personmark_is(&keys, turned_mark, fuzz_version, address) == fits);
    bool same = memcmp(data, mark, sizeof mark) == 0 || memcmp(data, turned_mark, sizeof mark) == 0;
    require(personmark_is(&keys, data, fuzz_version, address) == (fits && same));
    require(!personmark_is(&keys, mark, fuzz_other_version, address));
    if (fits) check_changed(&keys, mark, address);
    return 0;
}
