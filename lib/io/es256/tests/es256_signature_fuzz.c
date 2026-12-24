#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>
#include <stdlib.h>
#include <string.h>

#include "lib/io/es256/es256.h"
#include "lib/io/es256/tests/examples.h"

enum { ROOM = ES256_SIGNATURE_MAX_BYTES + 8, MOST_WORK_BYTES = 4240 };

static _Alignas(16) uint8_t work[ES256_WORK_BYTES];

int LLVMFuzzerTestOneInput(const uint8_t *data, size_t size);

static void require(bool holds) {
    if (!holds) {
        abort();
    }
}

static size_t changed_example(uint8_t signature[ROOM], const es256_example_t *good, const uint8_t *data, size_t size) {
    size_t length = good->signature_size + (size_t)(data[1] % 4u == 1u) - (size_t)(data[1] % 4u == 2u);
    memset(signature, 0, ROOM);
    memcpy(signature, good->signature, good->signature_size);
    for (size_t at = 2; at + 1 < size; at += 2) {
        signature[data[at] % ROOM] ^= data[at + 1];
    }
    return length;
}

static void check(const es256_example_t *good, const uint8_t *signature, size_t size) {
    bool same = size == good->signature_size && memcmp(signature, good->signature, size) == 0;
    es256_work_t room = {work, sizeof work, 0};
    es256_key_t key;
    es256_rc_t code;
    require(es256_key_set(&key, good->x, good->y) == ES256_OK);
    code = es256_verify(&key, (es256_bytes_t){good->message, sizeof good->message}, (es256_bytes_t){signature, size},
                        &room);
    require(same ? code == ES256_OK : code == ES256_E_FORM || code == ES256_E_BAD);
    require(room.used <= MOST_WORK_BYTES && (code != ES256_E_FORM || room.used == 0));
}

int LLVMFuzzerTestOneInput(const uint8_t *data, size_t size) {
    uint8_t signature[ROOM];
    const es256_example_t *good;
    size_t length;
    if (size < 2) {
        return 0;
    }
    good = &es256_examples[data[0] % ES256_EXAMPLES];
    check(good, data, size);
    length = changed_example(signature, good, data, size);
    check(good, signature, length);
    return 0;
}
