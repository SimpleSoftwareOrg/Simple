#include <stdbool.h>
#include <stdint.h>

#include "systems/trade/recipes/trade_drain/src/trade_drain_part.h"

void trade_drain_shape(trade_drain_line *line) {
    line->whole = 0;
    line->rest_milli = 0;
    if (!line->sized) return;
    line->whole = line->amount_milli / line->size_milli;
    line->rest_milli = line->amount_milli % line->size_milli;
    if (line->rest_milli >= 0) return;
    line->rest_milli += line->size_milli;
    line->whole -= 1;
}

bool trade_drain_sum_fits(int64_t left, int64_t right) {
    if (right > 0) return left <= INT64_MAX - right;
    return left >= INT64_MIN - right;
}
