#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>
#include <stdlib.h>
#include <string.h>

#include "systems/trade/recipes/recipes_keep/tests/recipes_keep_kit.h"

int LLVMFuzzerTestOneInput(const uint8_t *data, size_t size);

enum { KEY_POOL = 24, ACTIONS = 7, PART_BYTES = sizeof(recipes_part) };

typedef struct fuzz_reader {
    const uint8_t *data;
    size_t size;
    size_t place;
} fuzz_reader;

static uint8_t next_byte(fuzz_reader *reader) {
    if (reader->place >= reader->size) return 0;
    return reader->data[reader->place++];
}

static uint32_t next_key(fuzz_reader *reader) {
    uint8_t byte = next_byte(reader);
    if (byte >= 250u) return UINT32_MAX - (255u - byte);
    return byte % KEY_POOL;
}

static int32_t next_milli(fuzz_reader *reader) {
    uint8_t byte = next_byte(reader);
    if (byte == 255u) return INT32_MAX;
    if (byte == 254u) return INT32_MIN;
    if (byte == 253u) return 10000001;
    return (int32_t)byte * 1000 - 3000;
}

static void fuzz_recipe(fuzz_reader *reader) {
    recipes_part parts[RECIPES_PARTS_MAX + 1];
    uint8_t count = next_byte(reader) % (RECIPES_PARTS_MAX + 2u);
    uint32_t product = next_key(reader);
    memset(parts, 0, sizeof parts);
    uint32_t bytes = count;
    bytes *= PART_BYTES;
    for (uint32_t index = 0; index <= RECIPES_PARTS_MAX; index++) {
        parts[index].stock = next_key(reader);
        parts[index].amount_milli = next_milli(reader);
    }
    if (next_byte(reader) == 7u && bytes > 0u) bytes -= PART_BYTES;
    keep_recipe_bytes(product, count, parts, bytes);
}

static void fuzz_menu(fuzz_reader *reader) {
    uint32_t groups[RECIPES_KEEP_GROUPS];
    uint32_t pos_id = next_key(reader);
    uint8_t count = next_byte(reader) % 6u;
    uint8_t status = next_byte(reader) % 3u;
    for (uint32_t index = 0; index < RECIPES_KEEP_GROUPS; index++) groups[index] = next_key(reader);
    keep_item(pos_id, count, groups, status);
}

static void fuzz_size(fuzz_reader *reader) {
    uint32_t stock = next_key(reader);
    uint8_t unit = next_byte(reader) % 4u;
    int32_t milli = next_milli(reader);
    keep_size(stock, unit, milli);
}

static void fuzz_names(fuzz_reader *reader, uint8_t action) {
    uint32_t key = next_key(reader);
    bool stock = next_byte(reader) % 2u == 0u;
    if (action == 4u) keep_name(key, stock ? "Stock: Gin" : "A drink");
    if (action == 5u) keep_category(key, stock ? "Stock: Gin" : "Drinks");
}

static void fuzz_article(fuzz_reader *reader) {
    char code[] = "A";
    uint32_t stock = next_key(reader);
    uint8_t unit = 1u + next_byte(reader) % 2u;
    int32_t pack = next_milli(reader);
    code[0] = (char)('A' + next_byte(reader) % 16u);
    if (next_byte(reader) % 4u == 0u) stock += RECIPES_KEEP_OWN_STOCK_MIN;
    keep_article(code, unit, pack, stock);
}

static void fuzz_step(fuzz_reader *reader) {
    uint8_t action = next_byte(reader) % ACTIONS;
    if (action == 0u) fuzz_recipe(reader);
    if (action == 1u) keep_drop(next_key(reader));
    if (action == 2u) fuzz_size(reader);
    if (action == 3u) fuzz_menu(reader);
    if (action == 4u || action == 5u) fuzz_names(reader, action);
    if (action == 6u) fuzz_article(reader);
}

static bool names_end(const recipes_book *book) {
    for (uint32_t index = 0; index < book->item_count; index++) {
        if (memchr(book->items[index].name, 0, RECIPES_KEEP_NAME_BYTES) == NULL) return false;
    }
    for (uint32_t index = 0; index < book->category_count; index++) {
        if (memchr(book->categories[index].name, 0, RECIPES_KEEP_NAME_BYTES) == NULL) return false;
    }
    return true;
}

int LLVMFuzzerTestOneInput(const uint8_t *data, size_t size) {
    fuzz_reader reader = {.data = data, .size = size};
    const recipes_book *book = keep_reset();
    while (reader.place < reader.size) {
        fuzz_step(&reader);
        if (!keep_sorted(book) || !keep_drainable(book) || !keep_linked(book) || !names_end(book)) abort();
    }
    return 0;
}
