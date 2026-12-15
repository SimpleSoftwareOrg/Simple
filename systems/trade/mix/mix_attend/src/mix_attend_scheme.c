#include <string.h>

#include "systems/trade/mix/mix_attend/src/mix_attend_part.h"

static void put_series_name(rows *builder, const mix_attend_run *run) {
    for (uint32_t index = 0; index < run->schemes->event_count && index < MIX_SCHEME_EVENTS; index++) {
        const mix_scheme_event *event = &run->schemes->events[index];
        size_t length = 0;
        if (event->night != run->query.first || event->name[0] == 0) continue;
        if (memcmp(event->series, run->scratch->totals.picks[0].entry->key.series, MIX_SERIES_BYTES) != 0) continue;
        while (length < sizeof event->name && event->name[length] != 0) length++;
        rows_literal(builder, " of ");
        rows_text(builder, MIX_ATTEND_KEY_NAME, (core_str_t){.ptr = event->name, .len = length});
        return;
    }
}

void mix_attend_put_scheme(rows *builder, const mix_attend_run *run) {
    const mix_scheme_pick *pick = &run->scratch->totals.picks[0];
    rows_begin(builder, MIX_ATTEND_SHAPE_LINE);
    if (pick->source == MIX_SCHEME_OF_NIGHT) {
        rows_literal(builder, "Price scheme: set for this night.\n");
    } else if (pick->source == MIX_SCHEME_OF_SERIES) {
        rows_literal(builder, "Price scheme: the series");
        put_series_name(builder, run);
        rows_literal(builder, ".\n");
    } else if (pick->source == MIX_SCHEME_TWO_SERIES) {
        rows_literal(builder, "Two events with their own price schemes: each ticket counts as 1 visitor until this night has a scheme.\n");
    } else {
        rows_literal(builder, "No price scheme: each ticket counts as 1 visitor.\n");
    }
}

void mix_attend_put_each(rows *builder, const mix_attend_run *run, const mix_attend_price *price) {
    if (run->scratch->totals.picks[0].entry == NULL) return;
    rows_literal(builder, price->visitors.found == 0u ? ", not in the price scheme, " : ", ");
    rows_unsigned(builder, MIX_ATTEND_KEY_COUNT, price->visitors.low);
    if (price->visitors.low != price->visitors.high) {
        rows_literal(builder, " to ");
        rows_unsigned(builder, MIX_ATTEND_KEY_COUNT, price->visitors.high);
    }
    rows_literal(builder, price->visitors.high == 1u ? " visitor each" : " visitors each");
}

void mix_attend_put_plain_nights(rows *builder, const mix_attend_run *run) {
    const mix_attend_totals *totals = &run->scratch->totals;
    uint32_t plain = 0;
    for (int32_t night = run->query.first; night <= run->query.last; night++) {
        int32_t place = night - run->query.first;
        if (totals->nights[place].tickets_milli != 0 && totals->picks[place].entry == NULL) plain++;
    }
    if (plain == 0u) return;
    rows_begin(builder, MIX_ATTEND_SHAPE_LINE);
    rows_literal(builder, "Nights with no price scheme, each ticket 1 visitor: ");
    rows_unsigned(builder, MIX_ATTEND_KEY_COUNT, plain);
    rows_literal(builder, "\n");
}
