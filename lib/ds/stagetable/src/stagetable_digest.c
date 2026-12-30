#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>
#include <string.h>

#include "lib/ds/stagetable/src/stagetable_internal.h"
#include "lib/ds/stagetable/stagetable.h"
#include "mbedtls/sha256.h"

enum { SHA256_NOT_224 = 0, NUMBER_BYTES = 4, BITS = 8, BYTE_MASK = 0xFF };

static bool add_number(mbedtls_sha256_context *whole, uint32_t number) {
    unsigned char bytes[NUMBER_BYTES];
    for (uint32_t index = 0; index < NUMBER_BYTES; index++) bytes[index] = (number >> (index * BITS)) & BYTE_MASK;
    return mbedtls_sha256_update(whole, bytes, sizeof bytes) == 0;
}

static bool add_text(mbedtls_sha256_context *whole, const char *text) {
    size_t length = strlen(text);
    if (length > UINT32_MAX) return false;
    return add_number(whole, length & UINT32_MAX) &&
           mbedtls_sha256_update(whole, (const unsigned char *)text, length) == 0;
}

static bool add_steps(mbedtls_sha256_context *whole, const stagetable_step *steps, uint32_t count) {
    for (uint32_t index = 0; index < count; index++) {
        if (!add_number(whole, steps[index])) return false;
    }
    return true;
}

static bool add_row(mbedtls_sha256_context *whole, const stagetable_row *row) {
    const uint32_t numbers[] = {row->stage,  row->worker, row->gets,           row->gives,
                                row->undone, row->asker,  row->silence_minutes};
    for (size_t index = 0; index < sizeof numbers / sizeof numbers[0]; index++) {
        if (!add_number(whole, numbers[index])) return false;
    }
    return add_text(whole, row->name) && add_text(whole, row->doer) && add_steps(whole, row->follow, STAGETABLE_ANSWERS) &&
           add_steps(whole, row->beside, STAGETABLE_BESIDE_MOST) &&
           add_steps(whole, row->beside_without_screen, STAGETABLE_BESIDE_MOST);
}

static bool add_table(mbedtls_sha256_context *whole, const stagetable *table) {
    const uint32_t numbers[] = {table->own.count, table->last.count, table->work, table->grows.kind, table->grows.stage};
    for (size_t index = 0; index < sizeof numbers / sizeof numbers[0]; index++) {
        if (!add_number(whole, numbers[index])) return false;
    }
    for (uint32_t index = 0; index < stagetable_count(table); index++) {
        if (!add_row(whole, stagetable_at(table, index))) return false;
    }
    return true;
}

bool stagetable_digest(const stagetable *table, uint8_t digest[STAGETABLE_DIGEST_BYTES]) {
    mbedtls_sha256_context whole;
    bool made;
    mbedtls_sha256_init(&whole);
    made = mbedtls_sha256_starts(&whole, SHA256_NOT_224) == 0 && add_table(&whole, table) &&
           mbedtls_sha256_finish(&whole, digest) == 0;
    mbedtls_sha256_free(&whole);
    return made;
}
