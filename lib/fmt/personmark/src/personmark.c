#include "lib/fmt/personmark/personmark.h"

#include <string.h>

#include "lib/fmt/hmac/hmac.h"

enum {
    WORDS_BYTES = 8,
    LENGTH_PLACE = WORDS_BYTES + PERSONMARK_VERSION_BYTES,
    ADDRESS_PLACE = LENGTH_PLACE + 1,
    MESSAGE_MAX = ADDRESS_PLACE + PERSONMARK_ADDRESS_MAX,
    LOW_BYTE = 0xFF,
    SMALL_LETTER_BIT = 0x20
};

static const char personmark_words[] = "person 1";

typedef struct personmark_message {
    uint8_t bytes[MESSAGE_MAX];
    size_t length;
} personmark_message;

static void letters_small(uint8_t *text, size_t length) {
    for (size_t place = 0; place < length; place++) {
        if (text[place] >= 'A' && text[place] <= 'Z') text[place] |= SMALL_LETTER_BIT;
    }
}

static bool message_fill(personmark_message *message, const uint8_t *version, core_str_t address) {
    if (version == NULL || address.ptr == NULL) return false;
    if (address.len == 0u || address.len > PERSONMARK_ADDRESS_MAX) return false;
    memcpy(message->bytes, personmark_words, WORDS_BYTES);
    memcpy(message->bytes + WORDS_BYTES, version, PERSONMARK_VERSION_BYTES);
    message->bytes[LENGTH_PLACE] = address.len & LOW_BYTE;
    memcpy(message->bytes + ADDRESS_PLACE, address.ptr, address.len);
    letters_small(message->bytes + ADDRESS_PLACE, address.len);
    message->length = ADDRESS_PLACE + address.len;
    return true;
}

static bool key_usable(personmark_key key) {
    return key.bytes != NULL && key.length == PERSONMARK_KEY_BYTES;
}

static bool key_fits(personmark_key key, const personmark_message *message, const uint8_t *mark) {
    return key_usable(key) &&
           hmac_sha256_verify((hmac_bytes_t){key.bytes, key.length}, (hmac_bytes_t){message->bytes, message->length},
                              (hmac_bytes_t){mark, PERSONMARK_BYTES});
}

bool personmark_make(const personmark_keys *keys, const uint8_t version[PERSONMARK_VERSION_BYTES], core_str_t address,
                     uint8_t mark[PERSONMARK_BYTES]) {
    personmark_message message;
    if (mark == NULL) return false;
    bool made = keys != NULL && key_usable(keys->current) && message_fill(&message, version, address) &&
                hmac_sha256((hmac_bytes_t){keys->current.bytes, keys->current.length},
                            (hmac_bytes_t){message.bytes, message.length}, mark);
    if (!made) memset(mark, 0, PERSONMARK_BYTES);
    return made;
}

bool personmark_is(const personmark_keys *keys, const uint8_t mark[PERSONMARK_BYTES],
                   const uint8_t version[PERSONMARK_VERSION_BYTES], core_str_t address) {
    personmark_message message;
    if (keys == NULL || mark == NULL || !message_fill(&message, version, address)) return false;
    bool current = key_fits(keys->current, &message, mark);
    bool other = key_fits(keys->other, &message, mark);
    return current || other;
}
