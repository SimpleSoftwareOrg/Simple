#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#include "systems/trade/recipes/trade_drain/src/trade_drain_part.h"

static void keep_one_line(const trade_drain_line **earlier, const trade_drain_line **later, bool keep_larger) {
    if (*earlier == NULL || *later == NULL || (*earlier)->stock == (*later)->stock) return;
    bool earlier_larger = (*earlier)->stock > (*later)->stock;
    if (earlier_larger == keep_larger) *later = NULL;
    else *earlier = NULL;
}

static const trade_drain_line *line_at(const trade_drain_output *output, uint32_t index) {
    return index < output->line_count ? &output->lines[index] : NULL;
}

static trade_drain_rc plan_lines(const trade_drain_output *output, const trade_drain_output *other, uint32_t *total) {
    uint32_t mine = 0;
    uint32_t theirs = 0;
    bool overflow = false;
    *total = 0;
    while (mine < output->line_count || theirs < other->line_count) {
        const trade_drain_line *earlier = line_at(output, mine);
        const trade_drain_line *later = line_at(other, theirs);
        keep_one_line(&earlier, &later, false);
        if (earlier != NULL && later != NULL && !trade_drain_sum_fits(earlier->amount_milli, later->amount_milli)) overflow = true;
        mine += earlier != NULL ? 1u : 0u;
        theirs += later != NULL ? 1u : 0u;
        *total += 1u;
    }
    if (*total > TRADE_DRAIN_LINES_MAX) return TRADE_DRAIN_FULL;
    return overflow ? TRADE_DRAIN_OVERFLOW : TRADE_DRAIN_OK;
}

static trade_drain_line line_merged(const trade_drain_line *earlier, const trade_drain_line *later) {
    trade_drain_line merged = earlier != NULL ? *earlier : *later;
    if (earlier != NULL && later != NULL) {
        merged.amount_milli += later->amount_milli;
        if (later->sized) {
            merged.sized = true;
            merged.unit = later->unit;
            merged.size_milli = later->size_milli;
        }
    }
    trade_drain_shape(&merged);
    return merged;
}

static void merge_lines(trade_drain_output *output, const trade_drain_output *other, uint32_t total) {
    uint32_t mine = output->line_count;
    uint32_t theirs = other->line_count;
    for (uint32_t place = total; place > 0; place--) {
        const trade_drain_line *earlier = mine > 0 ? &output->lines[mine - 1] : NULL;
        const trade_drain_line *later = theirs > 0 ? &other->lines[theirs - 1] : NULL;
        keep_one_line(&earlier, &later, true);
        trade_drain_line merged = line_merged(earlier, later);
        mine -= earlier != NULL ? 1u : 0u;
        theirs -= later != NULL ? 1u : 0u;
        output->lines[place - 1] = merged;
    }
    output->line_count = total;
}

static void keep_one_missing(const trade_drain_missing **earlier, const trade_drain_missing **later, bool keep_larger) {
    if (*earlier == NULL || *later == NULL || (*earlier)->product == (*later)->product) return;
    bool earlier_larger = (*earlier)->product > (*later)->product;
    if (earlier_larger == keep_larger) *later = NULL;
    else *earlier = NULL;
}

static const trade_drain_missing *missing_at(const trade_drain_output *output, uint32_t index) {
    return index < output->unrecipied_count ? &output->unrecipied[index] : NULL;
}

static trade_drain_rc plan_missing(const trade_drain_output *output, const trade_drain_output *other, uint32_t *total) {
    uint32_t mine = 0;
    uint32_t theirs = 0;
    bool overflow = false;
    *total = 0;
    while (mine < output->unrecipied_count || theirs < other->unrecipied_count) {
        const trade_drain_missing *earlier = missing_at(output, mine);
        const trade_drain_missing *later = missing_at(other, theirs);
        keep_one_missing(&earlier, &later, false);
        if (earlier != NULL && later != NULL && !trade_drain_sum_fits(earlier->quantity_milli, later->quantity_milli)) overflow = true;
        mine += earlier != NULL ? 1u : 0u;
        theirs += later != NULL ? 1u : 0u;
        *total += 1u;
    }
    if (*total > TRADE_DRAIN_MISSING_MAX) return TRADE_DRAIN_FULL;
    return overflow ? TRADE_DRAIN_OVERFLOW : TRADE_DRAIN_OK;
}

static void merge_missing(trade_drain_output *output, const trade_drain_output *other, uint32_t total) {
    uint32_t mine = output->unrecipied_count;
    uint32_t theirs = other->unrecipied_count;
    for (uint32_t place = total; place > 0; place--) {
        const trade_drain_missing *earlier = mine > 0 ? &output->unrecipied[mine - 1] : NULL;
        const trade_drain_missing *later = theirs > 0 ? &other->unrecipied[theirs - 1] : NULL;
        keep_one_missing(&earlier, &later, true);
        trade_drain_missing merged = earlier != NULL ? *earlier : *later;
        if (earlier != NULL && later != NULL) merged.quantity_milli += later->quantity_milli;
        mine -= earlier != NULL ? 1u : 0u;
        theirs -= later != NULL ? 1u : 0u;
        output->unrecipied[place - 1] = merged;
    }
    output->unrecipied_count = total;
}

static trade_drain_rc worse(trade_drain_rc first, trade_drain_rc second) {
    if (first == TRADE_DRAIN_FULL || second == TRADE_DRAIN_FULL) return TRADE_DRAIN_FULL;
    return first != TRADE_DRAIN_OK ? first : second;
}

trade_drain_rc trade_drain_add(trade_drain_output *output, const trade_drain_output *other) {
    uint32_t line_total = 0;
    uint32_t missing_total = 0;
    if (output == NULL || other == NULL) return TRADE_DRAIN_ARG;
    if (!trade_drain_output_valid(output) || !trade_drain_output_valid(other)) return TRADE_DRAIN_ARG;
    trade_drain_rc result = worse(plan_lines(output, other, &line_total), plan_missing(output, other, &missing_total));
    if (result != TRADE_DRAIN_OK) return result;
    merge_lines(output, other, line_total);
    merge_missing(output, other, missing_total);
    return TRADE_DRAIN_OK;
}
