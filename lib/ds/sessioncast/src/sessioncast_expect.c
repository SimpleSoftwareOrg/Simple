#include <stdbool.h>
#include <stdint.h>

#include "lib/ds/sessioncast/sessioncast.h"
#include "lib/ds/sessioncast/src/sessioncast_internal.h"

enum { MEDIAN_HALVES = 2 };

enum { ONE_IN = 5, MARGIN_PARTS = 4 };

typedef struct sessioncast_ladder {
    const sessioncast_row *steps[SESSIONCAST_FROM_ROLE];
    uint32_t count;
} sessioncast_ladder;

static const sessioncast_row no_row;

static const sessioncast_row *row_or_none(const sessioncast_row *rows, uint32_t capacity, const sessioncast_key *key) {
    for (uint32_t step = 0; step < sessioncast_slots(capacity); step++) {
        const sessioncast_row *row = &rows[sessioncast_slot(key, step, capacity)];
        if (sessioncast_holds(row, key)) return row;
    }
    return &no_row;
}

static uint32_t sorted_into(const uint32_t *values, uint32_t *sorted) {
    uint32_t count = 0;
    for (; count < SESSIONCAST_RUNS && values[count] != 0; count++) {
        uint32_t place = count;
        for (; place > 0 && sorted[place - 1u] > values[count]; place--) sorted[place] = sorted[place - 1u];
        sorted[place] = values[count];
    }
    return count;
}

static uint32_t with_margin(uint32_t value) {
    uint32_t margin = value / MARGIN_PARTS + (value % MARGIN_PARTS != 0 ? 1u : 0u);
    return value > DEMAND_LARGEST - margin ? DEMAND_LARGEST : value + margin;
}

static uint32_t careful_rank(uint32_t runs) {
    uint32_t rank = (runs + 1u) / ONE_IN;
    return rank == 0 ? 1u : rank;
}

static sessioncast_forecast from_runs(const uint32_t *sorted, uint32_t runs, uint32_t figure) {
    sessioncast_forecast forecast = {.middle = sorted[(runs - 1u) / MEDIAN_HALVES] - 1u, .runs = runs};
    bool peak = figure == SESSIONCAST_PEAK_KIB;
    forecast.careful = peak ? with_margin(sorted[runs - 1u] - 1u) : sorted[runs - careful_rank(runs)] - 1u;
    return forecast;
}

static sessioncast_forecast from_first(uint32_t first) {
    sessioncast_from from = first == DEMAND_UNKNOWN ? SESSIONCAST_FROM_NOTHING : SESSIONCAST_FROM_FIRST;
    return (sessioncast_forecast){.middle = first, .careful = first, .from = from};
}

static void raise_to(sessioncast_forecast *forecast, uint32_t at_least, uint32_t figure) {
    uint32_t value;
    if (at_least == 0) return;
    value = figure == SESSIONCAST_PEAK_KIB ? with_margin(at_least - 1u) : at_least - 1u;
    if (forecast->careful != DEMAND_UNKNOWN && forecast->careful >= value) return;
    forecast->careful = value;
    forecast->raised = true;
}

static sessioncast_forecast forecast_of(const sessioncast_ladder *ladder, uint32_t figure, uint32_t first) {
    sessioncast_forecast forecast = from_first(first);
    uint32_t sorted[SESSIONCAST_RUNS];
    uint32_t at_least = 0;
    uint32_t runs = 0;
    for (uint32_t step = 0; step < ladder->count && runs < SESSIONCAST_ENOUGH; step++) {
        const sessioncast_row *row = ladder->steps[step];
        if (row->at_least[figure] > at_least) at_least = row->at_least[figure];
        runs = sorted_into(row->values[figure], sorted);
        if (runs < SESSIONCAST_ENOUGH) continue;
        forecast = from_runs(sorted, runs, figure);
        forecast.from = row->key.width;
    }
    raise_to(&forecast, at_least, figure);
    return forecast;
}

sessioncast_answer sessioncast_expect(const sessioncast_row *rows, uint32_t capacity, const sessioncast_question *question) {
    sessioncast_ladder ladder = {.count = 0};
    sessioncast_answer answer;
    for (uint32_t width = sessioncast_narrowest(&question->who); width <= SESSIONCAST_FROM_ROLE; width++) {
        sessioncast_key key = sessioncast_key_of(&question->who, width);
        ladder.steps[ladder.count] = row_or_none(rows, capacity, &key);
        ladder.count++;
    }
    for (uint32_t figure = 0; figure < SESSIONCAST_FIGURES; figure++) {
        answer.of[figure] = forecast_of(&ladder, figure, question->first.of[figure]);
    }
    return answer;
}
