#include "lib/ds/itembook/tests/itembook_kit.h"

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>
#include <string.h>

#include "lib/ds/itembook/itembook.h"

typedef struct itembook_kit_store {
    itembook_state state;
    itembook_row rows[KIT_ROWS];
} itembook_kit_store;

static itembook_kit_store g_store;
static itembook_kit_store g_before;
static itembook g_book;

const itembook *itembook_kit_begin(uint32_t capacity) {
    memset(&g_store, 0, sizeof g_store);
    g_book = (itembook){.state = &g_store.state, .rows = g_store.rows, .capacity = capacity};
    return &g_book;
}

itembook_key itembook_kit_key(uint64_t seq) {
    return (itembook_key){.seq = seq};
}

itembook_item itembook_kit_item(uint64_t seq, uint64_t parent) {
    itembook_item item = {.key = {.seq = seq}, .parent = {.seq = parent}, .kind = ITEMBOOK_PART, .origin = ITEMBOOK_OWNER};
    item.sight = ITEMBOOK_PUBLIC;
    item.stage = KIT_STAGE;
    return item;
}

itembook_answer itembook_kit_enter(const itembook_item *item) {
    return itembook_opened(&g_book, item);
}

itembook_rc itembook_kit_open(uint64_t seq, uint64_t parent) {
    itembook_item item = itembook_kit_item(seq, parent);
    return itembook_kit_enter(&item).rc;
}

itembook_rc itembook_kit_move(uint64_t seq, uint32_t table, uint32_t stage) {
    return itembook_moved(&g_book, &(itembook_move){.item = {.seq = seq}, .table = table, .stage = stage});
}

itembook_rc itembook_kit_wait(uint64_t seq, uint64_t other) {
    return itembook_needs(&g_book, &(itembook_need){.item = {.seq = seq}, .other = {.seq = other}, .waits = true});
}

itembook_rc itembook_kit_free(uint64_t seq, uint64_t other) {
    return itembook_needs(&g_book, &(itembook_need){.item = {.seq = seq}, .other = {.seq = other}});
}

itembook_rc itembook_kit_close(uint64_t seq) {
    return itembook_kit_close_at(seq, KIT_TIME);
}

itembook_rc itembook_kit_close_at(uint64_t seq, uint64_t time_ms) {
    return itembook_closed(&g_book, &(itembook_close){.item = {.seq = seq}, .time_ms = time_ms, .how = ITEMBOOK_DONE});
}

const itembook_row *itembook_kit_row(uint64_t seq) {
    itembook_key key = itembook_kit_key(seq);
    return itembook_find(&g_book, &key);
}

bool itembook_kit_waits(uint64_t seq) {
    itembook_key key = itembook_kit_key(seq);
    return itembook_waits(&g_book, &key);
}

uint32_t itembook_kit_state_pairs(void) {
    return g_store.state.pair_count;
}

uint32_t itembook_kit_state_open(void) {
    return g_store.state.open;
}

void itembook_kit_remember(void) {
    memcpy(&g_before, &g_store, sizeof g_before);
}

bool itembook_kit_unchanged(void) {
    return memcmp(&g_before, &g_store, sizeof g_before) == 0;
}

bool itembook_kit_all_zero(void) {
    const unsigned char *bytes = (const unsigned char *)&g_store;
    for (size_t index = 0; index < sizeof g_store; index++) {
        if (bytes[index] != 0) return false;
    }
    return true;
}
