#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>
#include <stdlib.h>
#include <string.h>

#include "systems/trade/supply/supply_report/tests/supply_report_bench.h"

int LLVMFuzzerTestOneInput(const uint8_t *data, size_t size);

enum { JSON_CAP = 1024, CALLS_MAX = 6, NIGHTS_SPREAD = 8, LINES_MAX = 6, SHIFTS_MAX = 4 };

typedef struct fuzz_reader {
    const uint8_t *data;
    size_t size;
    size_t place;
} fuzz_reader;

static const char *const names[] = {"date", "from_date", "to_date", "from", "to", "supplier", "x"};
static const char *const values[] = {"\"2027-01-01\"", "\"2027-01-02\"", "\"2027-01-04\"", "\"2027-01-08\"", "\"2027-03-05\"",
                                     "\"2026-02-30\"", "\"175000001\"", "\"175000002\"", "\"1750000010001\"", "\"17500000\"",
                                     "1", "null", "[]", "\"\""};
static const int32_t amounts[] = {0, 1, 999, 1000, 50000, 700000, -1000, 2000000000, INT32_MAX, INT32_MIN};

static char json[JSON_CAP];
static char first[sizeof(((report_bench_answer *)0)->text)];

static uint8_t next_byte(fuzz_reader *reader) {
    if (reader->place >= reader->size) return 0;
    return reader->data[reader->place++];
}

static int32_t next_amount(fuzz_reader *reader) {
    return amounts[next_byte(reader) % (sizeof amounts / sizeof amounts[0])];
}

static void require(bool holds) {
    if (!holds) abort();
}

static void put(const char *text) {
    size_t used = strlen(json);
    size_t length = strlen(text);
    if (used + length < JSON_CAP) memcpy(json + used, text, length + 1u);
}

static void build_json(fuzz_reader *reader) {
    uint8_t members = next_byte(reader) % 4u;
    json[0] = 0;
    put("{");
    for (uint8_t place = 0; place < members; place++) {
        if (place > 0u) put(",");
        put("\"");
        put(names[next_byte(reader) % (sizeof names / sizeof names[0])]);
        put("\":");
        put(values[next_byte(reader) % (sizeof values / sizeof values[0])]);
    }
    put("}");
}

static void stage_shelf(fuzz_reader *reader) {
    report_bench_article gin = {.code = "G-1", .name = "Gin case", .stock = REPORT_BENCH_GIN, .unit = SUPPLY_UNIT_ML, .pack_milli = 1};
    report_bench_bar();
    report_bench_supplier("175000002", "Second Drinks Ltd");
    gin.pack_milli = 1 + (next_amount(reader) & INT32_MAX) % 9000000;
    report_bench_article_add(1, &gin);
    if (next_byte(reader) % 2u == 0u) report_bench_price(1, 0, REPORT_BENCH_NIGHT + next_byte(reader) % NIGHTS_SPREAD, next_amount(reader));
    if (next_byte(reader) % 2u == 0u) report_bench_price(0, 1, REPORT_BENCH_NIGHT + next_byte(reader) % NIGHTS_SPREAD, next_amount(reader));
}

static void stage_night(fuzz_reader *reader, int32_t night) {
    uint8_t lines = next_byte(reader) % LINES_MAX;
    uint8_t shifts = next_byte(reader) % SHIFTS_MAX;
    supply_night *kept = report_bench_night(night, next_amount(reader), next_amount(reader));
    kept->flags = next_byte(reader) % 4u == 0u ? RECIPES_DRAINED_PARTIAL : 0u;
    for (uint8_t index = 0; index < lines; index++) {
        report_bench_drain(night, REPORT_BENCH_GIN + index % 3u, next_byte(reader) % 3u, next_amount(reader));
    }
    for (uint8_t index = 0; index < shifts; index++) report_bench_shift(night, 1u + index, next_amount(reader));
}

static void stage_full(fuzz_reader *reader) {
    if (next_byte(reader) % 4u != 0u) return;
    for (int32_t night = (int32_t)report_bench_nights()->count; night < SUPPLY_NIGHTS; night++) {
        (void)report_bench_night(REPORT_BENCH_NIGHT + NIGHTS_SPREAD + night, 0, 0);
    }
}

static void fuzz_call(fuzz_reader *reader) {
    uint16_t tool = (SUPPLY_TOOL_RESTOCK - 1u + next_byte(reader) % 5u) & UINT16_MAX;
    bool owned = tool >= SUPPLY_TOOL_RESTOCK && tool <= SUPPLY_TOOL_ORDER;
    const report_bench_answer *got;
    build_json(reader);
    got = report_bench_ask(tool, json);
    require(owned == got->replied);
    if (!owned) return;
    require(got->text[0] != 0);
    memcpy(first, got->text, sizeof first);
    got = report_bench_ask(tool, json);
    require(got->replied && strcmp(first, got->text) == 0);
}

int LLVMFuzzerTestOneInput(const uint8_t *data, size_t size) {
    fuzz_reader reader = {.data = data, .size = size};
    report_bench_reset();
    stage_shelf(&reader);
    for (int32_t night = 0; night < NIGHTS_SPREAD; night++) {
        if (next_byte(&reader) % 2u == 0u) stage_night(&reader, REPORT_BENCH_NIGHT + night);
    }
    stage_full(&reader);
    for (uint32_t calls = 0; calls < CALLS_MAX && reader.place < reader.size; calls++) fuzz_call(&reader);
    return 0;
}
