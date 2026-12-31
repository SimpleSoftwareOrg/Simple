#include <string.h>

#include "lib/fmt/hmac/hmac.h"
#include "lib/fmt/personseal/personseal.h"
#include "mbedtls/platform_util.h"

enum { SMALL_LETTER_BIT = 0x20 };

static void letters_small(uint8_t *text, size_t length) {
    for (size_t place = 0; place < length; place++) {
        if (text[place] >= 'A' && text[place] <= 'Z') text[place] |= SMALL_LETTER_BIT;
    }
}

bool personseal_digest(const uint8_t key[PERSONSEAL_KEY_BYTES], core_str_t address, uint8_t digest[PERSONSEAL_DIGEST_BYTES]) {
    uint8_t small[PERSONSEAL_ADDRESS_MOST];
    if (digest == NULL) return false;
    memset(digest, 0, PERSONSEAL_DIGEST_BYTES);
    if (key == NULL || address.ptr == NULL) return false;
    core_str_t bare = core_str_trim(address);
    if (bare.len == 0u || bare.len > sizeof small) return false;
    memcpy(small, bare.ptr, bare.len);
    letters_small(small, bare.len);
    bool made = hmac_sha256((hmac_bytes_t){key, PERSONSEAL_KEY_BYTES}, (hmac_bytes_t){small, bare.len}, digest);
    mbedtls_platform_zeroize(small, sizeof small);
    return made;
}
