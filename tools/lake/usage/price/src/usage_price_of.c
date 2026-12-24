#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>
#include <string.h>

#include "tools/lake/usage/price/usage_price.h"

enum { USAGE_MS_PER_DAY = 86400000 };

static const usage_price_column usage_price_columns[USAGE_KINDS] = {
    [USAGE_FRESH] = USAGE_PRICE_FRESH,       [USAGE_CACHE_READ] = USAGE_PRICE_CACHE_READ,
    [USAGE_WRITE_5M] = USAGE_PRICE_WRITE_5M, [USAGE_WRITE_1H] = USAGE_PRICE_WRITE_1H,
    [USAGE_OUT_TEXT] = USAGE_PRICE_OUT,      [USAGE_OUT_THINK] = USAGE_PRICE_OUT,
};

static bool add(uint64_t *sum, uint64_t number) {
    if (number > UINT64_MAX - *sum) return false;
    *sum += number;
    return true;
}

static bool is_known(const usage_answer *answer, uint32_t kind) {
    return (answer->known & (1u << kind)) != 0;
}

static bool prompt_of(const usage_answer *answer, uint64_t *prompt) {
    uint32_t kind;
    *prompt = 0;
    for (kind = USAGE_FRESH; kind <= USAGE_WRITE_1H; kind++) {
        if (is_known(answer, kind) && !add(prompt, answer->tokens[kind])) return false;
    }
    return true;
}

static bool is_newer(const usage_price_row *row, const usage_price_row *other) {
    if (row->from_day != other->from_day) return row->from_day > other->from_day;
    return row->above_prompt > other->above_prompt;
}

static const usage_price_row *row_of(const usage_prices *prices, const usage_answer *answer, uint64_t prompt) {
    const usage_price_row *best = NULL;
    int64_t day = answer->time_ms / USAGE_MS_PER_DAY;
    uint32_t index;
    for (index = 0; index < prices->count; index++) {
        const usage_price_row *row = &prices->rows[index];
        if (row->from_day > day || (row->above_prompt > 0 && row->above_prompt >= prompt)) continue;
        if (strcmp(row->model, answer->model) != 0) continue;
        if (best == NULL || is_newer(row, best)) best = row;
    }
    return best;
}

static bool add_kind(const usage_price_row *row, uint32_t column, uint64_t tokens, usage_cost *cost) {
    uint64_t price;
    if (row == NULL || (row->known & (1u << column)) == 0) return add(&cost->unpriced_tokens, tokens);
    price = row->prices[column];
    if (price != 0 && tokens > UINT64_MAX / price) return false;
    return add(&cost->millionths, tokens * price);
}

static bool add_kinds(const usage_price_row *row, const usage_answer *answer, usage_cost *cost) {
    uint32_t kind;
    for (kind = 0; kind < USAGE_KINDS; kind++) {
        if (!is_known(answer, kind)) {
            cost->partial = true;
            continue;
        }
        if (!add_kind(row, usage_price_columns[kind], answer->tokens[kind], cost)) return false;
    }
    return true;
}

bool usage_price_of(const usage_prices *prices, const usage_answer *answer, usage_cost *cost) {
    uint64_t prompt = 0;
    memset(cost, 0, sizeof *cost);
    if (answer->time_ms < 0 || !prompt_of(answer, &prompt)) return false;
    if (add_kinds(row_of(prices, answer, prompt), answer, cost)) return true;
    memset(cost, 0, sizeof *cost);
    return false;
}
