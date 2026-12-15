#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>
#include <stdlib.h>
#include <string.h>

#include "lib/rt/evcat/evcat.h"
#include "systems/trade/supply/supply_ask/tests/supply_ask_bench.h"

int LLVMFuzzerTestOneInput(const uint8_t *data, size_t size);

enum { JSON_CAP = 4096, CALLS_MAX = 6, ROWS_MOST = 4 };

typedef struct fuzz_reader {
    const uint8_t *data;
    size_t size;
    size_t place;
} fuzz_reader;

static const char *const names[] = {"supplier", "eik", "name", "code", "unit", "pack", "stock", "offset", "effective", "rows", "x"};
static const char *const values[] = {"\"175000001\"", "\"175000002\"", "\"1750000010001\"", "\"17500\"", "\"B-07\"", "\"C-24\"", "\"\"",
                                     "\"ml\"", "\"piece\"", "\"kg\"", "0", "1", "0.5", "\"24\"", "700.001", "100001", "-1", "201",
                                     "\"2027-02-02\"", "\"1999-12-31\"", "[]", "{}", "null", "true", "\"First Drinks\"", "4294967296"};
static const char *const row_values[] = {"1", "\"12.5\"", "1.234", "20", "9.5", "101", "-1", "\"x\"", "1000000", "1000000.01"};

static char json[JSON_CAP];
static uint32_t used;

static uint8_t next_byte(fuzz_reader *reader) {
    if (reader->place >= reader->size) return 0;
    return reader->data[reader->place++];
}

static void put(const char *text) {
    for (uint32_t index = 0; text[index] != 0 && used + 1u < JSON_CAP; index++) json[used++] = text[index];
    json[used] = 0;
}

static void put_rows(fuzz_reader *reader) {
    uint8_t count = next_byte(reader) % ROWS_MOST;
    put("[");
    for (uint8_t index = 0; index < count; index++) {
        if (index > 0u) put(",");
        put(next_byte(reader) % 2u == 0u ? "{\"code\":\"B-07\",\"net_price\":" : "{\"code\":\"Z\",\"net_price\":");
        put(row_values[next_byte(reader) % (sizeof row_values / sizeof row_values[0])]);
        put(",\"vat_percent\":");
        put(row_values[next_byte(reader) % (sizeof row_values / sizeof row_values[0])]);
        put("}");
    }
    put("]");
}

static void build(fuzz_reader *reader) {
    uint8_t count = next_byte(reader) % 7u;
    used = 0;
    put("{");
    for (uint8_t index = 0; index < count; index++) {
        uint8_t name = next_byte(reader) % (sizeof names / sizeof names[0]);
        if (index > 0u) put(",");
        put("\"");
        put(names[name]);
        put("\":");
        if (name == 9u) put_rows(reader);
        if (name != 9u) put(values[next_byte(reader) % (sizeof values / sizeof values[0])]);
    }
    put("}");
}

static const ev_entry *entry_of(uint16_t kind) {
    if (kind == SUPPLY_SUPPLIER_SET) return &supply_supplier_set_entry;
    if (kind == SUPPLY_ARTICLE_SET) return &supply_article_set_entry;
    if (kind == SUPPLY_PRICES_SET) return &supply_prices_set_entry;
    return NULL;
}

static bool outputs_hold(void) {
    bool is_error = false;
    uint32_t count = supply_bench_outputs();
    if (count == 0u || supply_bench_reply(&is_error) == NULL) return false;
    if (is_error && count != 1u) return false;
    for (uint32_t index = 0; index + 1u < count; index++) {
        const unsigned char *payload = NULL;
        uint32_t bytes = 0;
        const ev_entry *entry = entry_of(supply_bench_output_kind(index));
        if (entry == NULL || !supply_bench_output_payload(index, &payload, &bytes)) return false;
        if (evcat_layout(entry, payload, bytes) != EVCAT_VALID || evcat_values(entry, payload, bytes) != EVCAT_VALID) return false;
    }
    return true;
}

int LLVMFuzzerTestOneInput(const uint8_t *data, size_t size) {
    fuzz_reader reader = {data, size, 0};
    if (!supply_bench_reset() || !supply_bench_shelf()) abort();
    for (uint8_t call = 0; call < CALLS_MAX && reader.place < size; call++) {
        uint16_t tool = next_byte(&reader) % SUPPLY_TOOL_RESTOCK;
        build(&reader);
        if (supply_bench_ask(tool, json) != EVTEST_OK || !outputs_hold()) abort();
        if (supply_bench_fold_outputs() != EVTEST_OK) abort();
    }
    return 0;
}
