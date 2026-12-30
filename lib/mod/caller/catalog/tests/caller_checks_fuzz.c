#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>
#include <stdlib.h>
#include <string.h>

#include "lib/mod/caller/catalog/caller_checks.h"
#include "lib/rt/evcat/evcat.h"

enum { SORTS = 3, CONN_COUNTER_BYTES = 4, DIGEST_PLACE = 8, FIXED_MOST = CALLER_KNOWN_SEALED_BYTES };

int LLVMFuzzerTestOneInput(const uint8_t *data, size_t size);

typedef struct picture {
    uint32_t address_bytes;
    uint32_t name_bytes;
    uint32_t waiting;
    uint32_t waiting_free;
    uint8_t seal_version;
    uint8_t key_sort;
    uint8_t caller;
    bool counter;
    bool digest;
} picture;

static unsigned char payload[FIXED_MOST + CALLER_SEALED_TAIL_MAX];

static void require(bool holds) {
    if (!holds) abort();
}

static uint32_t number_at(uint32_t place, uint32_t width) {
    uint32_t number = 0;
    for (uint32_t index = width; index > 0; index--) number = number << 8 | payload[place + index - 1];
    return number;
}

static bool some_byte(uint32_t place, uint32_t bytes) {
    for (uint32_t index = 0; index < bytes; index++) {
        if (payload[place + index] != 0) return true;
    }
    return false;
}

static picture picture_of(const ev_entry *entry) {
    picture seen = {.counter = some_byte(0, CONN_COUNTER_BYTES), .digest = some_byte(DIGEST_PLACE, CALLER_DIGEST_BYTES)};
    if (entry == &caller_ask_sealed_entry) {
        seen.waiting = number_at(40, 4);
        seen.address_bytes = number_at(46, 2);
        seen.name_bytes = number_at(48, 2);
        seen.seal_version = payload[50];
        seen.caller = payload[52];
    }
    if (entry == &caller_known_sealed_entry) {
        seen.waiting = number_at(44, 4);
        seen.address_bytes = number_at(50, 2);
        seen.name_bytes = number_at(52, 2);
        seen.seal_version = payload[54];
        seen.key_sort = payload[55];
        seen.waiting_free = number_at(60, 4);
    }
    return seen;
}

static bool texts_wanted(const picture *seen) {
    if (seen->address_bytes > 0 && seen->address_bytes < 29) return false;
    if (seen->name_bytes > 0 && seen->name_bytes < 29) return false;
    if (seen->address_bytes + seen->name_bytes == 0) return seen->seal_version == 0;
    return seen->seal_version > 0;
}

static bool ask_wanted(const picture *seen) {
    if (seen->caller == 3 || !seen->counter || !seen->digest) return false;
    if (seen->name_bytes > 0 && seen->address_bytes == 0) return false;
    return texts_wanted(seen) && (seen->waiting > 0) == (seen->address_bytes + seen->name_bytes > 0);
}

static bool known_wanted(const picture *seen) {
    bool person = seen->key_sort == 1 && seen->waiting == 0;
    bool waiting = seen->key_sort == 3 && seen->waiting > 0;
    bool freed = seen->waiting_free == 0 || seen->waiting_free != seen->waiting;
    return (person || waiting) && freed && seen->digest && texts_wanted(seen);
}

static void expect_ask(void) {
    caller_ask_sealed ask;
    picture seen = picture_of(&caller_ask_sealed_entry);
    memcpy(&ask, payload, sizeof ask);
    require(caller_ask_sealed_sound(&ask) == ask_wanted(&seen));
}

static void expect_known(void) {
    caller_known_sealed known;
    picture seen = picture_of(&caller_known_sealed_entry);
    memcpy(&known, payload, sizeof known);
    require(caller_known_sealed_sound(&known) == known_wanted(&seen));
}

static void expect_refused(void) {
    caller_refused_sealed refused;
    picture seen = picture_of(&caller_refused_sealed_entry);
    memcpy(&refused, payload, sizeof refused);
    require(caller_refused_sealed_sound(&refused) == (seen.counter && seen.digest));
}

int LLVMFuzzerTestOneInput(const uint8_t *data, size_t size) {
    static const ev_entry *const entries[SORTS] = {&caller_ask_sealed_entry, &caller_known_sealed_entry, &caller_refused_sealed_entry};
    static void (*const expect[SORTS])(void) = {expect_ask, expect_known, expect_refused};
    if (size == 0) return 0;
    size_t sort = data[0] % SORTS;
    size_t given = size - 1 < entries[sort]->fixed_bytes ? size - 1 : entries[sort]->fixed_bytes;
    memset(payload, 0, sizeof payload);
    memcpy(payload, data + 1, given);
    picture seen = picture_of(entries[sort]);
    uint32_t tail = seen.address_bytes + seen.name_bytes;
    uint32_t length = entries[sort]->fixed_bytes + (tail > CALLER_SEALED_TAIL_MAX ? 0 : tail);
    evcat_validity layout = evcat_layout(entries[sort], payload, length);
    require(layout == (tail > CALLER_SEALED_TAIL_MAX ? EVCAT_TAIL_MISMATCH : EVCAT_VALID));
    if (layout == EVCAT_VALID) expect[sort]();
    return 0;
}
