#include "tools/lake/usage/price/tests/price_kit.h"

#include <string.h>

static usage_answer price_kit_given;

const usage_answer *price_kit_answer(const price_case *given) {
    memset(&price_kit_given, 0, sizeof price_kit_given);
    memcpy(price_kit_given.model, given->model, strlen(given->model));
    price_kit_given.time_ms = given->time_ms;
    price_kit_given.known = (1u << USAGE_KINDS) - 1u;
    memcpy(price_kit_given.tokens, given->tokens, sizeof given->tokens);
    return &price_kit_given;
}
