#include <stdbool.h>
#include <stdint.h>

#include "lib/base/core/narrow.h"
#include "systems/money/bank/view_card/src/view_card_glue.h"

void view_card_groups_reset(view_card_groups *groups) {
    groups->count = 0;
    groups->reserved = 0;
}

view_card_group *view_card_groups_find(view_card_groups *groups, int32_t cents) {
    uint32_t count = core_at_most_u32(groups->count, VIEW_CARD_GROUPS_CAP);
    for (uint32_t index = 0; index < count; index++) {
        if (groups->items[index].cents == cents) return &groups->items[index];
    }
    return NULL;
}

static void group_update(view_card_group *group, int64_t utc, uint32_t index) {
    group->times_count++;
    group->sum_cents += group->cents;
    if (utc < group->first_at) group->first_at = utc;
    if (utc > group->last_at) group->last_at = utc;
    if (group->sample_count >= VIEW_CARD_GROUP_TIMES_MAX) return;
    group->sample[group->sample_count] = core_at_most_u16(index, CARDPAY_NIGHT_SALES_MAX);
    group->sample_count++;
}

view_card_group *view_card_groups_add(view_card_groups *groups, int32_t cents, int64_t utc, uint32_t index) {
    view_card_group *existing = view_card_groups_find(groups, cents);
    view_card_group *created;
    if (existing != NULL) {
        group_update(existing, utc, index);
        return existing;
    }
    if (groups->count >= VIEW_CARD_GROUPS_CAP) return NULL;
    created = &groups->items[groups->count];
    *created = (view_card_group){.cents = cents,
                                 .times_count = 1,
                                 .sum_cents = cents,
                                 .first_at = utc,
                                 .last_at = utc,
                                 .sample_count = 1,
                                 .sample = {core_at_most_u16(index, CARDPAY_NIGHT_SALES_MAX)}};
    groups->count++;
    return created;
}

static uint64_t group_weight(const view_card_group *group) {
    return group->sum_cents < 0 ? 0u - (uint64_t)group->sum_cents : (uint64_t)group->sum_cents;
}

static bool group_comes_before(const view_card_group *left, const view_card_group *right) {
    uint64_t left_weight = group_weight(left);
    uint64_t right_weight = group_weight(right);
    if (left_weight != right_weight) return left_weight > right_weight;
    if (left->cents != right->cents) return left->cents > right->cents;
    return left->first_at < right->first_at;
}

void view_card_groups_sort(view_card_groups *groups) {
    uint32_t count = core_at_most_u32(groups->count, VIEW_CARD_GROUPS_CAP);
    for (uint32_t outer = 1; outer < count; outer++) {
        view_card_group current = groups->items[outer];
        uint32_t inner = outer;
        while (inner > 0 && group_comes_before(&current, &groups->items[inner - 1u])) {
            groups->items[inner] = groups->items[inner - 1u];
            inner--;
        }
        groups->items[inner] = current;
    }
}

void view_card_groups_from_missing(view_card_groups *groups, const cardpay_match *match) {
    uint32_t sales = core_at_most_u32(match->viva_sales, CARDPAY_NIGHT_SALES_MAX);
    view_card_groups_reset(groups);
    for (uint32_t position = 0; position < sales; position++) {
        const bank_cardpay_sale *sale = match->viva[position];
        if (match->viva_pair[position] != 0 || sale == NULL) continue;
        if (view_card_groups_add(groups, sale->amount_cents, sale->ins_utc, position) == NULL) return;
    }
}

void view_card_groups_from_extra(view_card_groups *groups, const cardpay_match *match) {
    uint32_t receipts = core_at_most_u32(match->fiscal_receipts, CARDPAY_NIGHT_RECEIPTS_MAX);
    view_card_groups_reset(groups);
    for (uint32_t position = 0; position < receipts; position++) {
        const money_sales_shared_kept *receipt = match->fiscal[position];
        if (match->fiscal_pair[position] != 0 || receipt == NULL) continue;
        if (view_card_groups_add(groups, receipt->card_cents, receipt->complete_utc, position) == NULL) return;
    }
}
