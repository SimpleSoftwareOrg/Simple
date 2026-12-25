#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "lib/rt/evcat/evcat.h"
#include "systems/trade/recipes/recipes_ask/tests/recipes_ask_bench.h"
#include "systems/trade/recipes/recipes_ask/tests/recipes_ask_data_kit.h"
#include "systems/trade/recipes/recipes_keep/tests/recipes_keep_kit.h"

int LLVMFuzzerTestOneInput(const uint8_t *data, size_t size);

enum { JSON_CAP = 4096, KEY_POOL = 14, CALLS_MAX = 6, RAW_MAX = 300 };

typedef struct fuzz_reader {
    const uint8_t *data;
    size_t size;
    size_t place;
} fuzz_reader;

typedef struct fuzz_json {
    char text[JSON_CAP];
    uint32_t used;
} fuzz_json;

static const char *const names[] = {"product", "components", "stock", "amount", "unit", "size", "category",
                                    "missing_only", "offset", "x", "date", "from", "to"};
static const char *const values[] = {"1", "3", "7", "12", "\"7\"", "\"new-2\"", "0", "-1", "40", "0.5", "\"0.125\"", "10000",
                                     "10000.001", "100000", "1e3", "true", "\"ml\"", "\"piece\"", "\"cl\"", "\"Stock: Gin\"",
                                     "\"Drinks\"", "[]", "{}", "null", "4294967295", "4294967296", "\"\"", "\"2026-12-05\"",
                                     "\"2026-12-01\"", "\"2026-12-07\"", "\"2025-11-01\"", "\"2026-02-30\""};

static fuzz_json json;
static unsigned char page_place[ROWS_TAIL_MAX];

static uint8_t next_byte(fuzz_reader *reader) {
    if (reader->place >= reader->size) return 0;
    return reader->data[reader->place++];
}

static void put(const char *text) {
    for (uint32_t index = 0; text[index] != 0 && json.used + 1u < JSON_CAP; index++) {
        json.text[json.used] = text[index];
        json.used++;
    }
    json.text[json.used] = 0;
}

static void put_value(fuzz_reader *reader) {
    put(values[next_byte(reader) % (sizeof values / sizeof values[0])]);
}

static void put_component(fuzz_reader *reader) {
    char stock[16];
    snprintf(stock, sizeof stock, "%u", 1u + next_byte(reader) % KEY_POOL);
    put("{\"stock\":");
    put(next_byte(reader) % 8u == 0u ? "\"x\"" : stock);
    put(",\"amount\":");
    put_value(reader);
    if (next_byte(reader) % 2u == 0u) {
        put(",\"unit\":");
        put_value(reader);
    }
    put("}");
}

static void put_components(fuzz_reader *reader) {
    uint8_t count = next_byte(reader) % 10u;
    put("[");
    for (uint8_t index = 0; index < count; index++) {
        if (index > 0u) put(",");
        put_component(reader);
    }
    put("]");
}

static void put_member(fuzz_reader *reader, uint8_t place) {
    uint8_t name = next_byte(reader) % (sizeof names / sizeof names[0]);
    if (place > 0u) put(",");
    put("\"");
    put(names[name]);
    put("\":");
    if (name == 1u && next_byte(reader) % 4u != 0u) {
        put_components(reader);
    } else {
        put_value(reader);
    }
}

static void build_json(fuzz_reader *reader) {
    uint8_t members = next_byte(reader) % 5u;
    json.used = 0;
    json.text[0] = 0;
    put("{");
    for (uint8_t place = 0; place < members; place++) put_member(reader, place);
    put("}");
}

static void stage_item(fuzz_reader *reader, uint32_t pos_id) {
    uint8_t kind = next_byte(reader) % 4u;
    if (kind == 0u) return;
    bench_item(pos_id, kind == 1u ? 7u : 3u, kind == 1u ? "Stock item" : "Drink");
    if (kind != 1u || next_byte(reader) % 3u == 0u) return;
    uint8_t unit = 1u + next_byte(reader) % 2u;
    int32_t size = 1000 * (1 + next_byte(reader));
    bench_size(pos_id, unit, size);
}

static void stage_nights(fuzz_reader *reader) {
    mix_sold_product sold[KEY_POOL];
    uint8_t nights = next_byte(reader) % 4u;
    for (uint8_t night = 0; night < nights; night++) {
        uint16_t count = next_byte(reader) % (KEY_POOL + 1u);
        for (uint16_t index = 0; index < count; index++) {
            sold[index].pos_id = 1u + next_byte(reader) % KEY_POOL;
            sold[index].quantity_milli = 1000 * (next_byte(reader) - 64);
            sold[index].cents = 0;
        }
        bench_night(BENCH_NIGHT - 4 + night * 3, count, sold);
    }
}

static void stage_book(fuzz_reader *reader) {
    recipes_part parts[RECIPES_PARTS_MAX] = {{1, 1000}, {2, 2000}, {3, 500}, {4, 40000}, {5, 1}, {6, 7}, {7, 9}, {8, 10}};
    bench_category(7, "Stock: Gin");
    bench_category(3, "Drinks");
    for (uint32_t pos_id = 1; pos_id <= KEY_POOL; pos_id++) stage_item(reader, pos_id);
    for (uint32_t product = 1; product <= KEY_POOL; product++) {
        if (next_byte(reader) % 3u == 0u) bench_recipe(product, next_byte(reader) % (RECIPES_PARTS_MAX + 1u), parts);
    }
    stage_nights(reader);
}

static void require(bool holds) {
    if (!holds) abort();
}

static void check_fact(void) {
    const unsigned char *payload = NULL;
    uint32_t bytes = 0;
    uint16_t kind = bench_output_kind(0);
    const ev_entry *entry = evcat_entry(&recipes_catalog, kind);
    require(kind == RECIPES_RECIPE_SET || kind == RECIPES_RECIPE_DROPPED || kind == RECIPES_SIZE_SET);
    require(entry != NULL && bench_output_payload(0, &payload, &bytes));
    require(evcat_values(entry, payload, bytes) == EVCAT_VALID);
}

static void check_call(uint32_t person) {
    bool is_error = false;
    const char *text = bench_reply(&is_error);
    uint32_t outputs = bench_outputs();
    require(text != NULL && text[0] != 0 && (outputs == 1u || outputs == 2u));
    if (outputs == 2u) {
        require(!is_error && person != 0u);
        check_fact();
    }
    require(bench_fold_outputs() == EVTEST_OK);
    require(keep_sorted(bench_kept()) && keep_drainable(bench_kept()));
}

static void take_raw(fuzz_reader *reader) {
    json.used = 0;
    while (json.used < RAW_MAX && reader->place < reader->size) {
        uint8_t byte = next_byte(reader);
        memcpy(&json.text[json.used], &byte, 1);
        json.used++;
    }
    json.text[json.used] = 0;
}

static void fuzz_call(fuzz_reader *reader) {
    uint16_t tool = next_byte(reader) % (RECIPES_TOOLS + 1u);
    uint32_t person = next_byte(reader) % 4u == 0u ? 0u : BENCH_PERSON;
    call_request call;
    if (next_byte(reader) < 32u) {
        take_raw(reader);
    } else {
        build_json(reader);
    }
    call = bench_call(tool, json.used);
    call.ticket.person = person;
    recipes_ask_kit_check_page(&call, json.text, json.used);
    require(bench_send(&call, json.text, json.used) == EVTEST_OK);
    check_call(person);
}

static void check_page(uint32_t product) {
    recipes_ask_place place = {.place = page_place, .capacity = sizeof page_place};
    rows_data data;
    rows_place row = {0};
    require(recipes_ask_product_collect(bench_kept(), product, &place));
    if (place.bytes == 0u) {
        require(recipes_book_item(bench_kept(), product) == NULL && recipes_book_recipe(bench_kept(), product) == NULL);
        return;
    }
    require(rows_data_open(&data, page_place, place.bytes, &recipes_ask_page_table));
    require(rows_data_next(&data, &row) && !rows_data_next(&data, &row));
}

int LLVMFuzzerTestOneInput(const uint8_t *data, size_t size) {
    fuzz_reader reader = {.data = data, .size = size};
    require(bench_reset());
    stage_book(&reader);
    require(bench_preset());
    for (uint32_t calls = 0; calls < CALLS_MAX && reader.place < reader.size; calls++) fuzz_call(&reader);
    for (uint32_t product = 1; product <= KEY_POOL + 1u; product++) check_page(product);
    return 0;
}
