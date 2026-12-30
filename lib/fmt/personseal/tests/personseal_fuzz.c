#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>
#include <stdlib.h>
#include <string.h>

#include "lib/fmt/personseal/personseal.h"

enum {
    HEAD_BYTES = 8,
    SEALED_MOST = PERSONSEAL_TEXT_MOST + PERSONSEAL_ADDED_BYTES,
    LONG_MOST = 3 * PERSONSEAL_PIECE_BYTES,
    LONG_SEALED = 3 * SEALED_MOST
};

static const uint8_t fuzz_key[PERSONSEAL_KEY_BYTES] = "an invented key of 32 bytes ...";
static uint8_t fuzz_sealed[SEALED_MOST];
static uint8_t fuzz_text[SEALED_MOST];
static uint8_t fuzz_long[LONG_MOST];
static uint8_t fuzz_blob[LONG_SEALED];
static uint8_t fuzz_back[LONG_MOST];

int LLVMFuzzerTestOneInput(const uint8_t *data, size_t size);

static void require(bool holds) {
    if (!holds) abort();
}

static personseal_label label_from(const uint8_t *data) {
    personseal_label label = {.key_sort = data[0] % 5u, .key_version = data[1], .text_sort = data[2] % (PERSONSEAL_TEXT_SORTS + 3u)};
    memcpy(&label.key_number, data + 4, sizeof label.key_number);
    return label;
}

static bool label_good(const personseal_label *label) {
    return label->key_sort >= 1u && label->key_sort <= 3u && label->key_version > 0u && personseal_most(label->text_sort) > 0u;
}

static void check_open(const personseal_label *label, core_str_t sealed) {
    personseal_room text = {fuzz_text, sizeof fuzz_text, 0};
    personseal_room again = {fuzz_sealed, sizeof fuzz_sealed, 0};
    personseal_rc result = personseal_open(fuzz_key, label, sealed, &text);
    require(result == PERSONSEAL_OK || text.length == 0u);
    require((result == PERSONSEAL_E_ARG) == !label_good(label));
    if (result != PERSONSEAL_OK) return;
    personseal_key key = {fuzz_key, (const uint8_t *)sealed.ptr};
    require(personseal_seal(key, label, (core_str_t){(const char *)fuzz_text, text.length}, &again) == PERSONSEAL_OK);
    require(again.length == sealed.len && memcmp(fuzz_sealed, sealed.ptr, sealed.len) == 0);
}

static void check_changed(personseal_label label, size_t length, size_t place) {
    personseal_room text = {fuzz_text, sizeof fuzz_text, 0};
    core_str_t sealed = {(const char *)fuzz_sealed, length};
    fuzz_sealed[place % length] ^= 1u;
    require(personseal_open(fuzz_key, &label, sealed, &text) == PERSONSEAL_DAMAGED);
    fuzz_sealed[place % length] ^= 1u;
    label.key_number ^= 1u;
    require(personseal_open(fuzz_key, &label, sealed, &text) == PERSONSEAL_DAMAGED);
    label.key_number ^= 1u;
    require(personseal_open(fuzz_key, &label, sealed, &text) == PERSONSEAL_OK);
}

static void check_round(const personseal_label *label, core_str_t rest) {
    personseal_room room = {fuzz_sealed, sizeof fuzz_sealed, 0};
    personseal_key key = {fuzz_key, (const uint8_t *)rest.ptr};
    core_str_t text = {rest.ptr + PERSONSEAL_NONCE_BYTES, rest.len - PERSONSEAL_NONCE_BYTES};
    bool fits = label_good(label) && text.len > 0u && text.len <= personseal_most(label->text_sort);
    require((personseal_seal(key, label, text, &room) == PERSONSEAL_OK) == fits);
    require(room.length == (fits ? text.len + PERSONSEAL_ADDED_BYTES : 0u));
    if (!fits) return;
    check_changed(*label, room.length, text.len);
    require(memcmp(fuzz_text, text.ptr, text.len) == 0);
}

static bool open_long(const personseal_label *label, core_str_t blob, personseal_room *text) {
    personseal_pieces pieces;
    if (personseal_pieces_open(&pieces, blob, text) != PERSONSEAL_OK) return false;
    while (personseal_pieces_next(&pieces)) (void)personseal_open(fuzz_key, label, pieces.piece, &pieces.part);
    return text->length > 0u;
}

static void seal_long(const personseal_label *label, core_str_t text, personseal_room *sealed) {
    personseal_pieces pieces;
    uint8_t nonce[PERSONSEAL_NONCE_BYTES] = {0};
    require(personseal_pieces_seal(&pieces, text, sealed) == PERSONSEAL_OK);
    while (personseal_pieces_next(&pieces)) {
        nonce[0]++;
        (void)personseal_seal((personseal_key){fuzz_key, nonce}, label, pieces.piece, &pieces.part);
    }
}

static size_t long_length(const uint8_t *data) {
    uint16_t number = 0;
    memcpy(&number, data, sizeof number);
    return 1u + number % LONG_MOST;
}

static void check_long(const personseal_label *label, core_str_t rest) {
    const uint8_t *bytes = (const uint8_t *)rest.ptr;
    size_t length = long_length(bytes);
    size_t most = personseal_most(label->text_sort);
    bool fits = label_good(label) && (length <= most || most == PERSONSEAL_PIECE_BYTES);
    personseal_room sealed = {fuzz_blob, sizeof fuzz_blob, 0};
    personseal_room text = {fuzz_back, sizeof fuzz_back, 0};
    for (size_t place = 0; place < length; place++) fuzz_long[place] = bytes[place % rest.len];
    seal_long(label, (core_str_t){(const char *)fuzz_long, length}, &sealed);
    require(sealed.length == (fits ? personseal_sealed_bytes(length) : 0u));
    if (!fits) return;
    require(open_long(label, (core_str_t){(const char *)fuzz_blob, sealed.length}, &text));
    require(text.length == length && memcmp(fuzz_back, fuzz_long, length) == 0);
    fuzz_blob[length] ^= 1u;
    require(!open_long(label, (core_str_t){(const char *)fuzz_blob, sealed.length}, &text) && text.length == 0u);
}

static void check_long_open(const personseal_label *label, core_str_t rest) {
    personseal_room text = {fuzz_back, sizeof fuzz_back, 0};
    if (open_long(label, rest, &text)) require(text.length == personseal_opened_bytes(rest.len));
}

int LLVMFuzzerTestOneInput(const uint8_t *data, size_t size) {
    if (size < HEAD_BYTES + PERSONSEAL_NONCE_BYTES) return 0;
    personseal_label label = label_from(data);
    core_str_t rest = {(const char *)data + HEAD_BYTES, size - HEAD_BYTES};
    check_open(&label, rest);
    check_round(&label, rest);
    check_long_open(&label, rest);
    check_long(&label, rest);
    return 0;
}
