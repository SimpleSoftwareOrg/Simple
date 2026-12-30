#include "lib/sim/testfit/testfit.h"
#include "systems/trade/supply/supply_report/tests/supply_report_goods_random.h"

#include <string.h>

#include "systems/trade/supply/supply_report/supply_report_goods.h"
#include "systems/trade/supply/supply_report/tests/supply_report_bench.h"

enum { FIRST_SPREAD = 20, LINES_MAX = 8, JSON_CAP = 96, DECIMAL = 10, JANUARY = 31, FEBRUARY = 28 };

typedef struct random_reader {
    const uint8_t *data;
    size_t size;
    size_t place;
    bool wild;
    uint8_t reserved[7];
} random_reader;

static const char digits[] = "0123456789";
static const uint32_t stocks[] = {REPORT_BENCH_GIN, REPORT_BENCH_TONIC, REPORT_BENCH_LEMON, 403};
static const int64_t wild_amounts[] = {0, 1, -1, INT32_MAX, INT32_MIN, 7000000000000000, -7000000000000000, INT64_MAX, INT64_MIN};

static supply_goods_scratch scratch;

static uint32_t next_byte(random_reader *reader) {
    if (reader->place >= reader->size) return 0;
    return reader->data[reader->place++];
}

static int64_t next_amount(random_reader *reader) {
    uint32_t low = next_byte(reader);
    if (reader->wild) return wild_amounts[low % (sizeof wild_amounts / sizeof wild_amounts[0])];
    return (int64_t)(low + 256u * next_byte(reader)) * 97 - 100000;
}

static void stage_shelf(random_reader *reader) {
    report_bench_article extra = {.code = "X-1", .name = "Extra", .unit = SUPPLY_UNIT_ML};
    report_bench_bar();
    extra.stock = stocks[next_byte(reader) % 4u];
    extra.pack_milli = reader->wild ? 1 : (int32_t)(1u + next_byte(reader) * 1000u);
    report_bench_article_add(0, &extra);
    for (uint32_t index = 0; index < 4u; index++) {
        uint32_t article = next_byte(reader) % 3u;
        int32_t night = REPORT_BENCH_NIGHT + (int32_t)(next_byte(reader) % 90u);
        report_bench_price(0, article, night, (int32_t)(1u + next_byte(reader) * 13u));
    }
}

static void stage_night(random_reader *reader, int32_t night) {
    uint32_t lines = next_byte(reader) % LINES_MAX;
    supply_night *kept = report_bench_night(night, 0, 0);
    kept->count = 0;
    kept->flags = next_byte(reader) % 5u == 0u ? RECIPES_DRAINED_PARTIAL : 0u;
    for (uint32_t index = 0; index < lines; index++) {
        uint32_t stock = stocks[next_byte(reader) % 4u];
        uint8_t unit = next_byte(reader) % 3u;
        report_bench_drain(night, stock, unit, next_amount(reader));
    }
}

static void stage_books(random_reader *reader) {
    uint32_t nights = next_byte(reader) % 40u;
    report_bench_reset();
    stage_shelf(reader);
    for (uint32_t index = 0; index < nights; index++) stage_night(reader, REPORT_BENCH_NIGHT + (int32_t)(next_byte(reader) % 90u));
    if (next_byte(reader) % 8u != 0u) return;
    for (int32_t night = 0; report_bench_nights()->count < SUPPLY_NIGHTS; night++) {
        testfit_sure(report_bench_night(REPORT_BENCH_NIGHT + 100 + night, 0, 0)->night == REPORT_BENCH_NIGHT + 100 + night);
    }
}

static void put(char *json, const char *text) {
    size_t used = strlen(json);
    size_t length = strlen(text);
    if (used + length < JSON_CAP) memcpy(json + used, text, length + 1u);
}

static void put_date(char *json, int32_t night) {
    int32_t day = night - REPORT_BENCH_NIGHT + 1;
    int32_t month = day < JANUARY ? 1 : (day < JANUARY + FEBRUARY ? 2 : 3);
    char text[] = "\"2027-00-00\"";
    day -= month == 1 ? 0 : (month == 2 ? JANUARY : JANUARY + FEBRUARY);
    day++;
    text[7] = digits[month % DECIMAL];
    text[9] = digits[day / DECIMAL % DECIMAL];
    text[10] = digits[day % DECIMAL];
    put(json, text);
}

static int64_t cents_in(const char *text) {
    const char *end = strstr(text, " EUR net");
    int64_t cents = 0;
    bool negative = false;
    for (const char *cursor = text; end != NULL && cursor < end; cursor++) {
        const char *digit = strchr(digits, *cursor);
        if (*cursor == '-') negative = true;
        if (digit != NULL && *digit != 0) cents = cents * DECIMAL + (digit - digits);
    }
    return negative ? -cents : cents;
}

static bool tool_agrees(int32_t first, int32_t last, const supply_goods_total *month) {
    char json[JSON_CAP] = "{\"from_date\":";
    const report_bench_answer *got;
    const char *total;
    put_date(json, first);
    put(json, ",\"to_date\":");
    put_date(json, last);
    put(json, "}");
    got = report_bench_ask(SUPPLY_TOOL_RESTOCK, json);
    if (!got->replied || got->is_error) return false;
    total = strstr(got->text, "Total: ");
    if (total == NULL) return month->held_nights == 0u && month->net_cents == 0;
    return cents_in(total) == month->net_cents;
}

static bool nights_make_the_month(const supply_goods_books *books, int32_t first, int32_t last, const supply_goods_total *month) {
    supply_goods_total night;
    int64_t net = 0;
    uint64_t held = 0;
    uint64_t incomplete = 0;
    uint64_t older = 0;
    uint32_t lines = 0;
    for (int32_t day = first; day <= last; day++) {
        supply_goods_night(books, day, &scratch, &night);
        if (month->known != 0u) net += night.net_cents;
        held |= night.held_nights << (uint32_t)(day - first);
        incomplete |= night.incomplete_nights << (uint32_t)(day - first);
        older |= night.older_nights << (uint32_t)(day - first);
        lines += night.uncosted_lines;
    }
    if (held != month->held_nights || incomplete != month->incomplete_nights || older != month->older_nights) return false;
    return month->known == 0u || (net == month->net_cents && lines == month->uncosted_lines);
}

bool goods_random_holds(const uint8_t *data, size_t size) {
    random_reader reader = {.data = data, .size = size};
    supply_goods_books books;
    supply_goods_total month;
    supply_goods_total again;
    int32_t first;
    int32_t last;
    reader.wild = next_byte(&reader) % 4u == 0u;
    stage_books(&reader);
    books = (supply_goods_books){.supply = report_bench_supply(), .nights = report_bench_nights()};
    first = REPORT_BENCH_NIGHT + (int32_t)(next_byte(&reader) % FIRST_SPREAD);
    last = first + (int32_t)(next_byte(&reader) % SUPPLY_REPORT_NIGHTS_MAX);
    if (!supply_goods_span(&books, (supply_goods_nights){first, last}, &scratch, &month)) return false;
    if (!supply_goods_span(&books, (supply_goods_nights){first, last}, &scratch, &again) || memcmp(&month, &again, sizeof month) != 0) return false;
    if (!nights_make_the_month(&books, first, last, &month)) return false;
    return reader.wild || (month.known != 0u && tool_agrees(first, last, &month));
}
