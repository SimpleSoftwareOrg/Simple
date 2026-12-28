#include <stdbool.h>
#include <stdint.h>

#include "systems/money/money/costs_rules/costs_rules.h"

typedef struct weight_tally {
    int64_t sum;
    uint32_t known;
    bool nonzero;
    bool too_large;
} weight_tally;

static bool within(int64_t cents) {
    return cents <= MONEY_COSTS_CENTS_MAX && cents >= -MONEY_COSTS_CENTS_MAX;
}

static bool askable(int64_t net_cents, uint32_t count) {
    return count != 0 && count <= MONEY_COSTS_ROWS_MAX && within(net_cents);
}

static weight_tally tally_of(const costs_weight *weights, uint32_t count) {
    weight_tally tally = {0, 0, false, false};
    for (uint32_t index = 0; index < count; index++) {
        int64_t cents = weights[index].known ? weights[index].cents : 0;
        if (!weights[index].known) continue;
        tally.known++;
        if (!within(cents)) tally.too_large = true;
        else tally.sum += cents;
        if (cents != 0) tally.nonzero = true;
    }
    return tally;
}

uint8_t costs_shares(int64_t net_cents, const costs_weight *weights, uint32_t count, int64_t *shares) {
    weight_tally tally;
    int64_t given = 0;
    bool equal;
    if (!askable(net_cents, count)) return COSTS_SHARES_BAD;
    tally = tally_of(weights, count);
    if (tally.known != 0 && tally.known != count) return COSTS_SHARES_UNKNOWN_WEIGHT;
    equal = !tally.nonzero;
    if (tally.too_large || (!equal && tally.sum == 0)) return COSTS_SHARES_BAD;
    for (uint32_t index = 0; index < count; index++) {
        int64_t part = equal ? net_cents / (int64_t)count : net_cents * weights[index].cents / tally.sum;
        shares[index] = part;
        given += part;
    }
    shares[count - 1] += net_cents - given;
    return COSTS_SHARES_DONE;
}
