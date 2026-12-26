#include <stddef.h>

#include "lib/mod/caller/catalog/caller_checks.h"

static bool digest_sound(const uint8_t digest[CALLER_DIGEST_BYTES]) {
    uint32_t together = 0;
    for (size_t index = 0; index < CALLER_DIGEST_BYTES; index++) together |= digest[index];
    return together != 0;
}

static bool names_a_connection(uint64_t conn) {
    return (conn & UINT32_MAX) != 0;
}

static bool length_sound(uint16_t bytes) {
    return bytes == 0 || bytes > CALLER_SEAL_ADDS;
}

static bool texts_sound(uint16_t address_bytes, uint16_t name_bytes, uint8_t seal_version) {
    bool has_text = address_bytes != 0 || name_bytes != 0;
    return length_sound(address_bytes) && length_sound(name_bytes) && has_text == (seal_version != 0);
}

static bool key_of_row_sound(uint8_t key_sort, uint32_t waiting) {
    return waiting == 0 ? key_sort == CALLER_KEY_OF_PERSON : key_sort == CALLER_KEY_OF_WAITING;
}

bool caller_ask_sealed_sound(const caller_ask_sealed *ask) {
    if (!names_a_connection(ask->conn) || !digest_sound(ask->address_digest) || ask->caller == CALLER_IS_CLAIMED) return false;
    if (!texts_sound(ask->address_bytes, ask->name_bytes, ask->seal_version)) return false;
    if (ask->address_bytes == 0) return ask->name_bytes == 0 && ask->waiting == 0;
    return ask->waiting != 0;
}

bool caller_known_sealed_sound(const caller_known_sealed *known) {
    if (!digest_sound(known->address_digest) || !key_of_row_sound(known->key_sort, known->waiting)) return false;
    if (known->waiting_free != 0 && known->waiting_free == known->waiting) return false;
    return texts_sound(known->address_bytes, known->name_bytes, known->seal_version);
}

bool caller_refused_sealed_sound(const caller_refused_sealed *refused) {
    return names_a_connection(refused->conn) && digest_sound(refused->address_digest);
}

bool caller_is_of_start(uint64_t conn, uint64_t starts) {
    return starts != 0 && conn >> CALLER_START_PLACE == starts;
}
