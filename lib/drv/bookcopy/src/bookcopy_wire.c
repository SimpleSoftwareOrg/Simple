#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>
#include <string.h>

#include "lib/drv/bookcopy/src/bookcopy_parts.h"
#include "lib/fmt/sha256/sha256.h"

_Static_assert(__BYTE_ORDER__ == __ORDER_LITTLE_ENDIAN__, "wire fields are little-endian");

bool bookcopy_book_sound(const bookcopy_book *book) {
    if (book == NULL) return false;
    return book->number >= 1u && book->number <= INT64_MAX && book->bytes >= 1u && book->bytes <= BOOKCOPY_BOOK_BYTES &&
           book->zero == 0u;
}

bool bookcopy_book_zero(const bookcopy_book *book) {
    static const bookcopy_book empty;
    return book != NULL && memcmp(book, &empty, sizeof empty) == 0;
}

bool bookcopy_same_book(const bookcopy_book *left, const bookcopy_book *right) {
    return left != NULL && right != NULL && memcmp(left, right, sizeof *left) == 0;
}

bool bookcopy_digest_matches(const unsigned char *bytes, uint32_t count, const uint8_t digest[BOOKCOPY_DIGEST_BYTES]) {
    uint8_t found[SHA256_BYTES] = {0};
    if (!sha256_of(bytes, count, found)) return false;
    return memcmp(found, digest, BOOKCOPY_DIGEST_BYTES) == 0;
}

static bool files_sound(const ports_kfs_t *files) {
    const ports_kfs_ops_t *ops = files->ops;
    if (ops == NULL || ops->read_all == NULL || ops->read_at == NULL || ops->truncate == NULL) return false;
    return ops->replace != NULL && ops->append_sync != NULL && ops->list != NULL && ops->remove != NULL &&
           ops->free_bytes != NULL;
}

static bool machines_unique(const bookcopy_config *config) {
    for (uint32_t left = 0; left < config->machine_count; left++) {
        for (uint32_t right = left + 1u; right < config->machine_count; right++) {
            if (config->machines[left] == config->machines[right]) return false;
        }
    }
    return true;
}

static bool line_sound(const bookcopy_line *line) {
    return line->ops != NULL && line->ops->send != NULL && line->ops->take != NULL;
}

bool bookcopy_config_sound(const bookcopy_config *config) {
    if (config == NULL || !files_sound(&config->files)) return false;
    if (!line_sound(&config->line)) return false;
    if (config->name.ptr == NULL || config->name.len == 0u || config->name.len > BOOKCOPY_NAME_MOST) return false;
    if (config->machine_count == 0u || config->machine_count > BOOKCOPY_MACHINES) return false;
    return machines_unique(config);
}

uint32_t bookcopy_peer_of(const bookcopy_config *config, uint16_t machine) {
    for (uint32_t index = 0; index < config->machine_count; index++) {
        if (config->machines[index] == machine) return index;
    }
    return config->machine_count;
}

static bool wire_sum(const bookcopy_wire *wire, uint8_t out[BOOKCOPY_SUM_BYTES]) {
    bookcopy_wire clean = *wire;
    uint8_t digest[SHA256_BYTES] = {0};
    memset(clean.sum, 0, sizeof clean.sum);
    if (!sha256_of(&clean, sizeof clean, digest)) return false;
    memcpy(out, digest, BOOKCOPY_SUM_BYTES);
    return true;
}

uint32_t bookcopy_wire_write(unsigned char *frame, uint16_t kind, const bookcopy_book *book) {
    bookcopy_wire wire = {.length = BOOKCOPY_WIRE_BYTES, .kind = kind};
    if (frame == NULL || (kind != BOOKCOPY_OFFER && kind != BOOKCOPY_HAVE) || !bookcopy_book_sound(book)) return 0;
    wire.book = *book;
    if (!wire_sum(&wire, wire.sum)) return 0;
    memcpy(frame, &wire, sizeof wire);
    return BOOKCOPY_WIRE_BYTES;
}

static bool wire_head_sound(const bookcopy_wire *wire) {
    if (wire->length != BOOKCOPY_WIRE_BYTES) return false;
    if (wire->kind != BOOKCOPY_OFFER && wire->kind != BOOKCOPY_HAVE) return false;
    return wire->zero == 0u && wire->rest == 0u;
}

uint16_t bookcopy_wire_read(const unsigned char *frame, uint32_t length, bookcopy_book *book) {
    bookcopy_wire wire = {0};
    uint8_t expected[BOOKCOPY_SUM_BYTES] = {0};
    if (book != NULL) memset(book, 0, sizeof *book);
    if (frame == NULL || book == NULL || length != BOOKCOPY_WIRE_BYTES) return 0;
    memcpy(&wire, frame, sizeof wire);
    if (!wire_head_sound(&wire) || !bookcopy_book_sound(&wire.book)) return 0;
    if (!wire_sum(&wire, expected) || memcmp(wire.sum, expected, sizeof expected) != 0) return 0;
    *book = wire.book;
    return wire.kind;
}
