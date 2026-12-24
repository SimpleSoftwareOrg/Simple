#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>
#include <stdlib.h>
#include <string.h>

#include "lib/fmt/personseal/personseal.h"

enum { HEAD_BYTES = 8, SEALED_MOST = PERSONSEAL_TEXT_MOST + PERSONSEAL_ADDED_BYTES };

static const uint8_t fuzz_key[PERSONSEAL_KEY_BYTES] = "an invented key of 32 bytes ...";
static uint8_t fuzz_sealed[SEALED_MOST];
static uint8_t fuzz_text[SEALED_MOST];

int LLVMFuzzerTestOneInput(const uint8_t *data, size_t size);

static void require(bool holds) {
    if (!holds) abort();
}

static personseal_label label_from(const uint8_t *data) {
    personseal_label label = {.key_sort = data[0] % 5u, .key_version = data[1], .text_sort = data[2] % 13u};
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

int LLVMFuzzerTestOneInput(const uint8_t *data, size_t size) {
    if (size < HEAD_BYTES + PERSONSEAL_NONCE_BYTES) return 0;
    personseal_label label = label_from(data);
    core_str_t rest = {(const char *)data + HEAD_BYTES, size - HEAD_BYTES};
    check_open(&label, rest);
    check_round(&label, rest);
    return 0;
}
