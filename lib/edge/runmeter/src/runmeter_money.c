#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#include "lib/base/core/str.h"
#include "lib/edge/runmeter/src/runmeter_inner.h"

enum { TEN = 10, DIGIT_MOST = 9, MILLION = 1000000, DOLLAR_DIGITS = 6, EXPONENT_MOST = 99 };

typedef struct dollar_digits {
    uint64_t number;
    int32_t power;
    bool rest;
} dollar_digits;

static bool digit_taken(dollar_digits *digits, uint64_t digit, bool fraction) {
    if (digits->number > (UINT64_MAX - DIGIT_MOST) / TEN) {
        digits->rest = digits->rest || digit != 0;
        return fraction;
    }
    digits->number = digits->number * TEN + digit;
    digits->power -= fraction ? 1 : 0;
    return true;
}

static bool scaled(dollar_digits *digits, uint64_t *millionths) {
    for (; digits->power > 0 && digits->number != 0; digits->power--) {
        if (digits->number > INT64_MAX / TEN) return false;
        digits->number *= TEN;
    }
    for (; digits->power < 0 && digits->number != 0; digits->power++) {
        digits->rest = digits->rest || digits->number % TEN != 0;
        digits->number /= TEN;
    }
    if (digits->number >= (uint64_t)INT64_MAX - (digits->rest ? 1u : 0u)) return false;
    *millionths = digits->number + (digits->rest ? 1u : 0u);
    return true;
}

static bool exponent_taken(dollar_digits *digits, core_str_t text, size_t place) {
    int32_t exponent = 0;
    bool minus = place + 1u < text.len && text.ptr[place + 1u] == '-';
    for (size_t next = place + 1u; next < text.len; next++) {
        unsigned char sign = (unsigned char)text.ptr[next];
        if (sign == '+' || sign == '-') continue;
        exponent = exponent * TEN + (int32_t)(sign - '0');
        if (exponent > EXPONENT_MOST) return false;
    }
    digits->power += minus ? -exponent : exponent;
    return true;
}

bool runmeter_dollars(core_str_t text, uint64_t *millionths) {
    dollar_digits digits = {.power = DOLLAR_DIGITS};
    bool fraction = false;
    size_t place = 0;
    for (; place < text.len && text.ptr[place] != 'e' && text.ptr[place] != 'E'; place++) {
        unsigned char sign = (unsigned char)text.ptr[place];
        if (sign == '-') return false;
        if (sign == '.') {
            fraction = true;
        } else if (!digit_taken(&digits, (uint64_t)(sign - '0'), fraction)) {
            return false;
        }
    }
    return exponent_taken(&digits, text, place) && scaled(&digits, millionths);
}

static bool prompt_of(const uint64_t *tokens, uint64_t *prompt) {
    *prompt = 0;
    for (uint32_t kind = RUNMETER_FRESH; kind <= RUNMETER_CACHE_WRITE; kind++) {
        if (tokens[kind] > UINT64_MAX - *prompt) return false;
        *prompt += tokens[kind];
    }
    return true;
}

static const runmeter_price *price_for(const runmeter *meter, uint64_t prompt) {
    core_str_t model = {meter->model, meter->model_len};
    const runmeter_price *best = NULL;
    for (uint32_t index = 0; index < meter->run.price_count; index++) {
        const runmeter_price *row = &meter->run.prices[index];
        if (!core_str_eq(row->model, model)) continue;
        if (row->above_prompt != 0 && row->above_prompt >= prompt) continue;
        if (best == NULL || row->above_prompt > best->above_prompt) best = row;
    }
    return best;
}

static bool kind_added(const runmeter_price *row, uint32_t kind, uint64_t tokens, uint64_t *sum) {
    uint64_t price = row->prices[kind];
    if (tokens == 0) return true;
    if ((row->known >> kind & 1u) == 0) return false;
    if (price != 0 && tokens > (UINT64_MAX - *sum) / price) return false;
    *sum += tokens * price;
    return true;
}

bool runmeter_priced(const runmeter *meter, const uint64_t *tokens, uint64_t *millionths) {
    const runmeter_price *row;
    uint64_t prompt;
    uint64_t sum = 0;
    if (!prompt_of(tokens, &prompt)) return false;
    row = price_for(meter, prompt);
    if (row == NULL) return false;
    for (uint32_t kind = 0; kind < RUNMETER_KINDS; kind++) {
        if (!kind_added(row, kind, tokens[kind], &sum)) return false;
    }
    *millionths = sum / MILLION + (sum % MILLION != 0 ? 1u : 0u);
    return true;
}
