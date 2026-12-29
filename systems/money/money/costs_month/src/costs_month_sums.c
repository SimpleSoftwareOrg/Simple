#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#include "systems/money/money/costs_month/src/costs_month_part.h"

void costs_month_add(costs_month *out, int64_t *sum, int64_t cents) {
    int64_t next = 0;
    if (__builtin_add_overflow(*sum, cents, &next)) {
        out->gaps |= COSTS_MONTH_GAP_OVERFLOW;
        return;
    }
    *sum = next;
}

static void forget_sums(costs_month *out) {
    out->sums_known = false;
    out->gross_cents = 0;
    out->net_cents = 0;
    out->tip_cents = 0;
    out->night_cents = 0;
    out->month_cents = 0;
    out->ahead_cents = 0;
    out->ahead_below_cents = 0;
}

bool costs_month_goods_whole(const costs_month_goods *goods) {
    bool counted = goods->nights_without == 0 && goods->items_without_price == 0 && goods->products_without_recipe == 0;
    return goods->known && counted && goods->drinks_covered >= goods->drinks_sold;
}

static void take_goods(const costs_month_input *input, costs_month *out) {
    const costs_month_goods *goods = &input->goods;
    out->goods = *goods;
    if (goods->known) out->estimated = true;
    if (!costs_month_goods_whole(goods)) out->gaps |= COSTS_MONTH_GAP_GOODS;
}

static void take_left(costs_month *out) {
    int64_t goods = out->goods.known ? out->goods.net_cents : 0;
    int64_t left = 0;
    if (__builtin_sub_overflow(out->net_cents, out->night_cents, &left) || __builtin_sub_overflow(left, goods, &left) ||
        __builtin_sub_overflow(left, out->month_cents, &left)) {
        out->gaps |= COSTS_MONTH_GAP_OVERFLOW;
        forget_sums(out);
        return;
    }
    out->left_cents = left;
}

void costs_month_decide(const costs_month_input *input, costs_month *out) {
    take_goods(input, out);
    if ((out->gaps & COSTS_MONTH_GAP_OVERFLOW) != 0) forget_sums(out);
    if ((out->gaps & COSTS_MONTH_GAP_NO_VAT) != 0) {
        out->net_known = false;
        out->net_cents = 0;
    }
    if (out->has_lines && out->net_known && out->sums_known) take_left(out);
    out->left_known = out->has_lines && out->net_known && out->sums_known && out->begun;
}
