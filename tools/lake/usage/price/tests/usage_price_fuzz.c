#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>
#include <stdlib.h>
#include <string.h>

#include "lib/base/core/buf.h"
#include "tools/lake/usage/price/usage_price.h"

enum { FUZZ_TEXT_BYTES = 32768, FUZZ_ANSWER_BYTES = 10, FUZZ_ROW_BYTES = 8, FUZZ_MS_PER_DAY = 86400000 };

static const char *const fuzz_models[] = {"m", "n", "m+fast", "o"};
static const char *const fuzz_days[] = {"1970-01-01", "1970-01-02", "1970-01-03", "1970-13-01"};

static usage_prices fuzz_prices;
static usage_answer fuzz_answer;
static char fuzz_text[FUZZ_TEXT_BYTES];

static void expect(bool holds) {
    if (!holds) abort();
}

static uint64_t known_tokens(void) {
    uint64_t sum = 0;
    uint32_t kind;
    for (kind = 0; kind < USAGE_KINDS; kind++) {
        uint64_t tokens = (fuzz_answer.known & (1u << kind)) != 0 ? fuzz_answer.tokens[kind] : 0;
        sum = tokens > UINT64_MAX - sum ? UINT64_MAX : sum + tokens;
    }
    return sum;
}

static void take_answer(const uint8_t *data) {
    uint32_t kind;
    memset(&fuzz_answer, 0, sizeof fuzz_answer);
    memcpy(fuzz_answer.model, fuzz_models[data[0] % 4u], strlen(fuzz_models[data[0] % 4u]));
    fuzz_answer.time_ms = (int64_t)(data[1] % 4u) * FUZZ_MS_PER_DAY;
    fuzz_answer.known = data[2] % (1u << USAGE_KINDS);
    for (kind = 0; kind < USAGE_KINDS; kind++) fuzz_answer.tokens[kind] = (uint64_t)data[3 + kind] << (data[9] % 64u);
}

static void check_table(core_str_t text) {
    usage_cost cost;
    if (usage_prices_read(&fuzz_prices, text) != USAGE_PRICES_OK) {
        expect(fuzz_prices.count == 0 && fuzz_prices.line > 0);
        return;
    }
    expect(fuzz_prices.count == fuzz_prices.line && fuzz_prices.count <= USAGE_PRICE_ROWS);
    if (!usage_price_of(&fuzz_prices, &fuzz_answer, &cost)) {
        expect(cost.millionths == 0 && cost.unpriced_tokens == 0 && !cost.partial);
        return;
    }
    expect(cost.unpriced_tokens <= known_tokens());
    expect(cost.partial == (fuzz_answer.known != (1u << USAGE_KINDS) - 1u));
    if (cost.millionths == 0 && fuzz_prices.count == 0) expect(cost.unpriced_tokens == known_tokens());
}

static void put_price(core_buf_t *text, uint8_t byte) {
    core_buf_put_char(text, '\t');
    if (byte == 0) core_buf_put_char(text, '-');
    if (byte != 0) core_buf_put_u64(text, (uint64_t)byte << (byte % 57u));
}

static core_str_t build_table(const uint8_t *data, size_t size) {
    core_buf_t text;
    size_t row;
    uint32_t column;
    expect(core_buf_init(&text, fuzz_text, sizeof fuzz_text));
    for (row = 0; row + FUZZ_ROW_BYTES <= size; row += FUZZ_ROW_BYTES) {
        core_buf_put_str(&text, core_str_from_cstr(fuzz_models[data[row] % 3u]));
        core_buf_put_char(&text, '\t');
        core_buf_put_str(&text, core_str_from_cstr(fuzz_days[data[row] == UINT8_MAX ? 3u : data[row + 1] % 3u]));
        core_buf_put_char(&text, '\t');
        core_buf_put_u64(&text, data[row + 2]);
        for (column = 0; column < USAGE_PRICE_COLUMNS; column++) put_price(&text, data[row + 3 + column]);
        core_buf_put_str(&text, core_str_from_cstr("\tx\n"));
    }
    return core_buf_str(&text);
}

int LLVMFuzzerTestOneInput(const uint8_t *data, size_t size) {
    core_str_t raw;
    if (size < FUZZ_ANSWER_BYTES) return 0;
    take_answer(data);
    raw = (core_str_t){(const char *)data + FUZZ_ANSWER_BYTES, size - FUZZ_ANSWER_BYTES};
    check_table(raw);
    check_table(build_table(data + FUZZ_ANSWER_BYTES, size - FUZZ_ANSWER_BYTES));
    return 0;
}
