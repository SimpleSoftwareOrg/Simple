#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>
#include <stdlib.h>
#include <string.h>

#include "apps/factory/scan/scan_login.h"

enum { FUZZ_FIRST_BYTE = 0x21, FUZZ_LAST_BYTE = 0x7e };

int LLVMFuzzerTestOneInput(const uint8_t *data, size_t size);

static scan_login_room fuzz_room;
static scan_login_room fuzz_again;
static scan_tokens fuzz_tokens;
static scan_tokens fuzz_check;

static void fuzz_require(bool holds) {
    if (!holds) abort();
}

static void fuzz_check_tokens(const scan_tokens *tokens) {
    fuzz_require(tokens->has_refresh);
    fuzz_require(tokens->count >= 1u && tokens->count <= SCAN_TOKENS_MAX);
    for (size_t idx = 0; idx < tokens->count; idx++) {
        const scan_key *item = &tokens->items[idx];
        fuzz_require(item->len >= 1u && item->len <= SCAN_TOKEN_MAX);
        for (size_t pos = 0; pos < item->len; pos++) {
            fuzz_require(item->bytes[pos] >= FUZZ_FIRST_BYTE && item->bytes[pos] <= FUZZ_LAST_BYTE);
        }
    }
}

int LLVMFuzzerTestOneInput(const uint8_t *data, size_t size) {
    bool accepted;
    bool repeated;
    memset(&fuzz_room, 0, sizeof fuzz_room);
    accepted = scan_login_take(data, size, &fuzz_room, &fuzz_tokens);
    memset(&fuzz_again, UINT8_MAX, sizeof fuzz_again);
    memset(&fuzz_check, UINT8_MAX, sizeof fuzz_check);
    repeated = scan_login_take(data, size, &fuzz_again, &fuzz_check);
    fuzz_require(accepted == repeated);
    fuzz_require(memcmp(&fuzz_tokens, &fuzz_check, sizeof fuzz_tokens) == 0);
    if (!accepted) {
        fuzz_require(!fuzz_tokens.has_refresh && fuzz_tokens.count == 0u);
        return 0;
    }
    fuzz_require(size >= 1u && size <= SCAN_LOGIN_FILE_MAX);
    fuzz_check_tokens(&fuzz_tokens);
    return 0;
}
