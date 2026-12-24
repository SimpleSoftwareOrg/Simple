#include "lib/fmt/personseal/tests/personseal_kit.h"

#include <string.h>

enum { KIT_PERSON = 7, KIT_FILL = 0xC3 };

const uint8_t personseal_kit_key[PERSONSEAL_KEY_BYTES] = {
    0x00, 0x01, 0x02, 0x03, 0x04, 0x05, 0x06, 0x07, 0x08, 0x09, 0x0a, 0x0b, 0x0c, 0x0d, 0x0e, 0x0f,
    0x10, 0x11, 0x12, 0x13, 0x14, 0x15, 0x16, 0x17, 0x18, 0x19, 0x1a, 0x1b, 0x1c, 0x1d, 0x1e, 0x1f};

const uint8_t personseal_kit_other_key[PERSONSEAL_KEY_BYTES] = {
    0xa0, 0xa1, 0xa2, 0xa3, 0xa4, 0xa5, 0xa6, 0xa7, 0xa8, 0xa9, 0xaa, 0xab, 0xac, 0xad, 0xae, 0xaf,
    0xb0, 0xb1, 0xb2, 0xb3, 0xb4, 0xb5, 0xb6, 0xb7, 0xb8, 0xb9, 0xba, 0xbb, 0xbc, 0xbd, 0xbe, 0xbf};

const uint8_t personseal_kit_nonce[PERSONSEAL_NONCE_BYTES] = {0x40, 0x41, 0x42, 0x43, 0x44, 0x45,
                                                              0x46, 0x47, 0x48, 0x49, 0x4a, 0x4b};

static uint8_t kit_sealed[PERSONSEAL_KIT_SEALED_MOST];
static uint8_t kit_text[PERSONSEAL_KIT_SEALED_MOST];
static size_t kit_text_length;

personseal_label personseal_kit_label(uint8_t text_sort) {
    return (personseal_label){
        .key_number = KIT_PERSON, .key_sort = PERSONSEAL_OF_PERSON, .key_version = 1, .text_sort = text_sort};
}

core_str_t personseal_kit_view(const uint8_t *bytes, size_t length) { return (core_str_t){(const char *)bytes, length}; }

core_str_t personseal_kit_seal(const personseal_label *label, core_str_t text) {
    personseal_key key = {personseal_kit_key, personseal_kit_nonce};
    personseal_room room = {kit_sealed, sizeof kit_sealed, 0};
    if (personseal_seal(key, label, text, &room) != PERSONSEAL_OK) return (core_str_t){NULL, 0};
    return personseal_kit_view(kit_sealed, room.length);
}

personseal_rc personseal_kit_open(const personseal_label *label, core_str_t sealed) {
    personseal_room room = {kit_text, sizeof kit_text, 0};
    memset(kit_text, KIT_FILL, sizeof kit_text);
    personseal_rc result = personseal_open(personseal_kit_key, label, sealed, &room);
    kit_text_length = room.length;
    return result;
}

core_str_t personseal_kit_opened(void) { return personseal_kit_view(kit_text, kit_text_length); }

bool personseal_kit_opened_zero(void) {
    for (size_t place = 0; place < sizeof kit_text; place++) {
        if (kit_text[place] != 0 && kit_text[place] != KIT_FILL) return false;
    }
    return kit_text_length == 0;
}
