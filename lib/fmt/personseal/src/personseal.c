#include "lib/fmt/personseal/personseal.h"

#include <string.h>

#include "lib/fmt/personseal/src/personseal_parts.h"
#include "mbedtls/chachapoly.h"

enum {
    WORDS_BYTES = 8,
    KEY_SORT_PLACE = WORDS_BYTES,
    TEXT_SORT_PLACE,
    VERSION_PLACE,
    NUMBER_PLACE,
    BOUND_BYTES = NUMBER_PLACE + sizeof(uint32_t),
    BYTE_BITS = 8
};

static const char personseal_words[] = "sealed 1";

static const size_t personseal_mosts[PERSONSEAL_TEXT_SORTS + 1] = {
    [PERSONSEAL_ADDRESS] = PERSONSEAL_ADDRESS_MOST,
    [PERSONSEAL_NAME] = PERSONSEAL_NAME_MOST,
    [PERSONSEAL_PASSKEY_NAME] = PERSONSEAL_PASSKEY_NAME_MOST,
    [PERSONSEAL_KEYRING_NAME] = PERSONSEAL_KEYRING_NAME_MOST,
    [PERSONSEAL_NOTICE_TITLE] = PERSONSEAL_NOTICE_TITLE_MOST,
    [PERSONSEAL_NOTICE_WORDS] = PERSONSEAL_NOTICE_WORDS_MOST,
    [PERSONSEAL_ANSWER_NOTE] = PERSONSEAL_ANSWER_NOTE_MOST,
    [PERSONSEAL_AGENT_TALK] = PERSONSEAL_AGENT_TALK_MOST,
    [PERSONSEAL_MESSAGE] = PERSONSEAL_MESSAGE_MOST,
    [PERSONSEAL_MESSAGE_ANSWER] = PERSONSEAL_MESSAGE_ANSWER_MOST,
    [PERSONSEAL_FIRST_LINE] = PERSONSEAL_FIRST_LINE_MOST,
    [PERSONSEAL_QUESTION] = PERSONSEAL_QUESTION_MOST,
    [PERSONSEAL_REQUEST_WORDS] = PERSONSEAL_REQUEST_WORDS_MOST,
    [PERSONSEAL_STANDING_YES] = PERSONSEAL_STANDING_YES_MOST,
    [PERSONSEAL_PROOF] = PERSONSEAL_PROOF_MOST,
    [PERSONSEAL_REMARK] = PERSONSEAL_REMARK_MOST,
    [PERSONSEAL_REASON] = PERSONSEAL_REASON_MOST,
    [PERSONSEAL_PURSE_NAME] = PERSONSEAL_PURSE_NAME_MOST,
    [PERSONSEAL_FILE_PIECE] = PERSONSEAL_FILE_PIECE_MOST,
};

size_t personseal_most(uint8_t text_sort) {
    return text_sort <= PERSONSEAL_TEXT_SORTS ? personseal_mosts[text_sort] : 0u;
}

static bool label_ok(const personseal_label *label) {
    return label != NULL && label->key_sort >= PERSONSEAL_OF_PERSON && label->key_sort <= PERSONSEAL_OF_WAITING &&
           label->key_version > 0u && personseal_most(label->text_sort) > 0u;
}

static void bound_fill(uint8_t bound[BOUND_BYTES], const personseal_label *label) {
    uint32_t rest = label->key_number;
    memcpy(bound, personseal_words, WORDS_BYTES);
    bound[KEY_SORT_PLACE] = label->key_sort;
    bound[TEXT_SORT_PLACE] = label->text_sort;
    bound[VERSION_PLACE] = label->key_version;
    for (size_t place = NUMBER_PLACE; place < BOUND_BYTES; place++) {
        bound[place] = rest & UINT8_MAX;
        rest >>= BYTE_BITS;
    }
}

bool personseal_apart(core_str_t input, const personseal_room *room) {
    const void *text = input.ptr;
    const uint8_t *first = text;
    const uint8_t *second = room->bytes;
    return first < second ? first + input.len <= second : second + room->capacity <= first;
}

static personseal_rc arguments(const personseal_label *label, core_str_t input, personseal_room *room) {
    if (room == NULL) return PERSONSEAL_E_ARG;
    room->length = 0;
    if (room->bytes == NULL || input.ptr == NULL || !label_ok(label) || !personseal_apart(input, room)) return PERSONSEAL_E_ARG;
    return PERSONSEAL_OK;
}

static bool encrypted(personseal_key key, const personseal_label *label, core_str_t text, uint8_t *sealed) {
    uint8_t bound[BOUND_BYTES];
    uint8_t *covered = sealed + PERSONSEAL_NONCE_BYTES;
    mbedtls_chachapoly_context cipher;
    bound_fill(bound, label);
    memcpy(sealed, key.nonce, PERSONSEAL_NONCE_BYTES);
    mbedtls_chachapoly_init(&cipher);
    bool made = mbedtls_chachapoly_setkey(&cipher, key.bytes) == 0 &&
                mbedtls_chachapoly_encrypt_and_tag(&cipher, text.len, key.nonce, bound, sizeof bound,
                                                   (const uint8_t *)text.ptr, covered, covered + text.len) == 0;
    mbedtls_chachapoly_free(&cipher);
    return made;
}

static bool decrypted(const uint8_t *key, const personseal_label *label, core_str_t sealed, uint8_t *text) {
    uint8_t bound[BOUND_BYTES];
    size_t length = sealed.len - PERSONSEAL_ADDED_BYTES;
    const uint8_t *nonce = (const uint8_t *)sealed.ptr;
    const uint8_t *covered = nonce + PERSONSEAL_NONCE_BYTES;
    mbedtls_chachapoly_context cipher;
    bound_fill(bound, label);
    mbedtls_chachapoly_init(&cipher);
    bool opened = mbedtls_chachapoly_setkey(&cipher, key) == 0 &&
                  mbedtls_chachapoly_auth_decrypt(&cipher, length, nonce, bound, sizeof bound, covered + length, covered,
                                                  text) == 0;
    mbedtls_chachapoly_free(&cipher);
    return opened;
}

personseal_rc personseal_seal(personseal_key key, const personseal_label *label, core_str_t text, personseal_room *sealed) {
    personseal_rc result = arguments(label, text, sealed);
    if (result != PERSONSEAL_OK) return result;
    if (key.bytes == NULL || key.nonce == NULL) return PERSONSEAL_E_ARG;
    if (text.len == 0u || text.len > personseal_most(label->text_sort)) return PERSONSEAL_E_LENGTH;
    if (sealed->capacity < text.len + PERSONSEAL_ADDED_BYTES) return PERSONSEAL_E_ROOM;
    if (!encrypted(key, label, text, sealed->bytes)) return PERSONSEAL_E_CIPHER;
    sealed->length = text.len + PERSONSEAL_ADDED_BYTES;
    return PERSONSEAL_OK;
}

personseal_rc personseal_open(const uint8_t key[PERSONSEAL_KEY_BYTES], const personseal_label *label, core_str_t sealed,
                              personseal_room *text) {
    personseal_rc result = arguments(label, sealed, text);
    if (result != PERSONSEAL_OK) return result;
    if (key == NULL) return PERSONSEAL_E_ARG;
    if (sealed.len <= PERSONSEAL_ADDED_BYTES) return PERSONSEAL_DAMAGED;
    size_t length = sealed.len - PERSONSEAL_ADDED_BYTES;
    if (length > personseal_most(label->text_sort)) return PERSONSEAL_DAMAGED;
    if (text->capacity < length) return PERSONSEAL_E_ROOM;
    if (!decrypted(key, label, sealed, text->bytes)) return PERSONSEAL_DAMAGED;
    text->length = length;
    return PERSONSEAL_OK;
}
