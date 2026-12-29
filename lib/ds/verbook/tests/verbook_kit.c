#include "lib/ds/verbook/tests/verbook_kit.h"

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>
#include <string.h>

#include "lib/ds/verbook/verbook.h"

enum { STEP_S = 10 };

static const uint64_t g_senders[] = {0, 3, VERBOOK_KIT_SENDER};
const verbook_setup verbook_kit_setup = {.senders = g_senders, .sender_count = 3};

static verbook g_book;
static verbook g_before;
static uint64_t g_now;

verbook *verbook_kit_begin(void) {
    memset(&g_book, 0, sizeof g_book);
    g_now = VERBOOK_KIT_NOW;
    return &g_book;
}

verbook *verbook_kit_run(uint32_t versions) {
    verbook *book = verbook_kit_begin();
    for (uint32_t version = 1; version <= versions; version++) {
        if (verbook_kit_take(version, version) != VERBOOK_DONE || verbook_kit_start() != VERBOOK_DONE) return NULL;
    }
    return book;
}

uint64_t verbook_kit_now(void) {
    g_now += STEP_S;
    return g_now;
}

verbook_digest verbook_kit_digest(uint32_t version) {
    verbook_digest digest = {{version & UINT8_MAX}};
    digest.bytes[VERBOOK_DIGEST - 1] = version >> 8u & UINT8_MAX;
    return digest;
}

verbook_order verbook_kit_order(uint32_t version, uint64_t number) {
    verbook_order order = {.sender = VERBOOK_KIT_SENDER, .number = number, .file = VERBOOK_FILE_WHOLE};
    order.digest = verbook_kit_digest(version);
    order.ordered_s = verbook_kit_now();
    return order;
}

verbook_rc verbook_kit_take(uint32_t version, uint64_t number) {
    verbook_order order = verbook_kit_order(version, number);
    return verbook_take_order(&g_book, &verbook_kit_setup, &order, verbook_kit_now());
}

verbook_rc verbook_kit_start(void) {
    return verbook_make_current(&g_book, &verbook_kit_setup, verbook_kit_now());
}

verbook_rc verbook_kit_back(uint32_t version) {
    verbook_digest digest = verbook_kit_digest(version);
    return verbook_go_back(&g_book, version == 0 ? NULL : &digest, verbook_kit_now());
}

verbook_rc verbook_kit_bar(uint32_t version) {
    verbook_digest digest = verbook_kit_digest(version);
    return verbook_bar(&g_book, &digest, verbook_kit_now());
}

uint32_t verbook_kit_version(verbook_state state) {
    const verbook_row *row = verbook_first(&g_book, state);
    return row == NULL ? 0 : row->digest.bytes[0] + 256u * row->digest.bytes[VERBOOK_DIGEST - 1];
}

bool verbook_kit_may_delete(uint32_t version) {
    verbook_digest digest = verbook_kit_digest(version);
    return verbook_may_delete(&g_book, &digest);
}

void verbook_kit_remember(void) {
    memcpy(&g_before, &g_book, sizeof g_before);
}

bool verbook_kit_unchanged(void) {
    return memcmp(&g_before, &g_book, sizeof g_before) == 0;
}
