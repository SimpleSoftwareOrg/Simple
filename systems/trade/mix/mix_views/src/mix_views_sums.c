#include "lib/view/words/words.h"
#include "systems/trade/mix/mix_views/src/mix_views_part.h"

enum { NOON = 12, TWO_DIGITS = 10 };

static int64_t group_total(const mix_views_sum *groups) {
    int64_t total = 0;
    for (uint32_t group = 0; group < MIX_VIEWS_GROUPS; group++) total += groups[group].cents;
    return total;
}

static void put_none(rows *builder, const mix_views_totals *totals, uint32_t count) {
    if (count + totals->paid_only > 0u) return;
    rows_begin(builder, MIX_VIEWS_SHAPE_LINE);
    rows_literal(builder, "No sales.\n");
}

static void put_mismatch(rows *builder, const mix_views_totals *totals) {
    if (totals->paired_total_cents == totals->paired_money_cents) return;
    rows_begin(builder, MIX_VIEWS_SHAPE_LINE);
    rows_literal(builder, "Mismatch at the bar: receipts ");
    words_put_euro(builder, MIX_VIEWS_KEY_CENTS, totals->paired_total_cents);
    rows_literal(builder, ", payments ");
    words_put_euro(builder, MIX_VIEWS_KEY_CENTS, totals->paired_money_cents);
    rows_literal(builder, ".\n");
}

static void put_discount_tills(rows *builder, const mix_views_totals *totals) {
    static const char *const tills[MIX_VIEWS_TILLS] = {" unknown-till receipt", " door receipt", " bar receipt", " other-till receipt"};
    bool first = true;
    for (uint32_t till = 0; till < MIX_VIEWS_TILLS; till++) {
        uint32_t count = totals->discount_tills[till];
        if (count == 0u) continue;
        if (!first) rows_literal(builder, ", ");
        rows_unsigned(builder, MIX_VIEWS_KEY_COUNT, count);
        rows_literal(builder, tills[till]);
        if (count != 1u) rows_literal(builder, "s");
        first = false;
    }
}

static void put_discount_rates(rows *builder, const mix_views_totals *totals) {
    bool first = true;
    for (uint32_t rate = 0; rate < MIX_VIEWS_RATES; rate++) {
        if (totals->discount_rates[rate] == 0u) continue;
        rows_literal(builder, first ? " (" : ", ");
        rows_unsigned(builder, MIX_VIEWS_KEY_COUNT, rate);
        rows_literal(builder, "%: ");
        rows_unsigned(builder, MIX_VIEWS_KEY_COUNT, totals->discount_rates[rate]);
        first = false;
    }
    rows_literal(builder, ")");
}

static void put_discounts(rows *builder, const mix_views_totals *totals) {
    if (totals->discounts == 0u) return;
    rows_begin(builder, MIX_VIEWS_SHAPE_LINE);
    rows_literal(builder, "Discounts: ");
    words_put_euro(builder, MIX_VIEWS_KEY_CENTS, totals->discount_cents);
    rows_literal(builder, " on ");
    put_discount_tills(builder, totals);
    put_discount_rates(builder, totals);
    rows_literal(builder, ", not taken off the sales above.\n");
}

static void put_above(rows *builder, const mix_views_totals *totals) {
    if (totals->above_cents == 0) return;
    rows_begin(builder, MIX_VIEWS_SHAPE_LINE);
    rows_literal(builder, "Receipt totals above their lines: ");
    words_put_euro(builder, MIX_VIEWS_KEY_CENTS, totals->above_cents);
    rows_literal(builder, ", not in the sales above.\n");
}

static void put_gap(rows *builder, const mix_views_totals *totals) {
    put_discounts(builder, totals);
    put_above(builder, totals);
    if (totals->discounts == 0u && totals->above_cents == 0) return;
    rows_begin(builder, MIX_VIEWS_SHAPE_LINE);
    rows_literal(builder, "Income by receipt totals: ");
    words_put_euro(builder, MIX_VIEWS_KEY_CENTS, totals->income_cents);
    rows_literal(builder, ".\n");
}

static void put_left_out(rows *builder, const mix_views_totals *totals) {
    mix_views_put_gone(builder, totals->lines_gone);
    mix_views_put_more(builder, totals->lines_more);
    mix_views_put_paid_only(builder, totals->paid_only);
}

static void put_product(rows *builder, const mix_views_run *run, uint32_t item) {
    const mix_views_sum *sum = &run->scratch->totals.items[item];
    rows_begin(builder, MIX_VIEWS_SHAPE_LINE);
    mix_views_put_item(builder, run->book, item);
    rows_literal(builder, ": ");
    mix_views_put_quantity(builder, sum->quantity_milli);
    rows_literal(builder, " for ");
    words_put_euro(builder, MIX_VIEWS_KEY_CENTS, sum->cents);
    mix_views_put_share(builder, sum->cents, group_total(run->scratch->totals.groups));
    rows_literal(builder, "\n");
}

void mix_views_fill_products(rows *builder, const void *subject) {
    const mix_views_run *run = subject;
    rows_begin(builder, MIX_VIEWS_SHAPE_LINE);
    rows_literal(builder, "Sales per product, ");
    mix_views_put_range(builder, &run->query);
    rows_literal(builder, ": total ");
    words_put_euro(builder, MIX_VIEWS_KEY_CENTS, group_total(run->scratch->totals.groups));
    rows_literal(builder, ", bar income ");
    words_put_euro(builder, MIX_VIEWS_KEY_CENTS, run->scratch->totals.bar_cents);
    if (run->query.category != 0u) {
        rows_literal(builder, "; category ");
        mix_views_put_group(builder, run->book, run->query.category - 1u);
    }
    rows_literal(builder, "\n");
    for (uint32_t place = 0; place < run->count; place++) put_product(builder, run, run->scratch->order[place]);
    put_none(builder, &run->scratch->totals, run->count);
    put_gap(builder, &run->scratch->totals);
    put_mismatch(builder, &run->scratch->totals);
    put_left_out(builder, &run->scratch->totals);
}

static void put_counted(rows *builder, const char *label, const mix_views_sum *sum) {
    if (sum->quantity_milli == 0 && sum->cents == 0) return;
    rows_begin(builder, MIX_VIEWS_SHAPE_LINE);
    rows_literal(builder, label);
    mix_views_put_quantity(builder, sum->quantity_milli);
    rows_literal(builder, "\n");
}

static uint32_t put_groups(rows *builder, const mix_views_run *run, int64_t total) {
    const mix_views_totals *totals = &run->scratch->totals;
    uint32_t shown = 0;
    for (uint32_t group = 0; group < MIX_VIEWS_GROUPS; group++) {
        if (totals->groups[group].cents == 0 && totals->groups[group].quantity_milli == 0) continue;
        rows_begin(builder, MIX_VIEWS_SHAPE_LINE);
        mix_views_put_sum(builder, run->book, group, &totals->groups[group]);
        mix_views_put_share(builder, totals->groups[group].cents, total);
        rows_literal(builder, "\n");
        shown++;
    }
    return shown;
}

static void put_tips(rows *builder, int64_t cents) {
    if (cents == 0) return;
    rows_begin(builder, MIX_VIEWS_SHAPE_LINE);
    rows_literal(builder, "Tips: ");
    words_put_euro(builder, MIX_VIEWS_KEY_CENTS, cents);
    rows_literal(builder, "\n");
}

void mix_views_fill_categories(rows *builder, const void *subject) {
    const mix_views_run *run = subject;
    const mix_views_totals *totals = &run->scratch->totals;
    int64_t total = group_total(totals->groups);
    rows_begin(builder, MIX_VIEWS_SHAPE_LINE);
    rows_literal(builder, "Sales per category, ");
    mix_views_put_range(builder, &run->query);
    rows_literal(builder, ": total ");
    words_put_euro(builder, MIX_VIEWS_KEY_CENTS, total);
    rows_literal(builder, "\n");
    put_none(builder, totals, put_groups(builder, run, total));
    put_counted(builder, "Comps at the door: ", &totals->comps);
    put_tips(builder, totals->tips_cents);
    put_gap(builder, totals);
    put_left_out(builder, totals);
}

static void put_hour(rows *builder, const mix_views_run *run, uint32_t hour) {
    const mix_views_sum *groups = run->scratch->totals.hours[hour];
    bool first = true;
    rows_begin(builder, MIX_VIEWS_SHAPE_LINE);
    if (hour < TWO_DIGITS) rows_literal(builder, "0");
    rows_unsigned(builder, MIX_VIEWS_KEY_COUNT, hour);
    rows_literal(builder, ":00 total ");
    words_put_euro(builder, MIX_VIEWS_KEY_CENTS, group_total(groups));
    for (uint32_t group = 0; group < MIX_VIEWS_GROUPS; group++) {
        if (groups[group].cents == 0 && groups[group].quantity_milli == 0) continue;
        rows_literal(builder, first ? ": " : "; ");
        mix_views_put_sum(builder, run->book, group, &groups[group]);
        first = false;
    }
    rows_literal(builder, "\n");
}

static bool hour_sold(const mix_views_sum *groups) {
    for (uint32_t group = 0; group < MIX_VIEWS_GROUPS; group++) {
        if (groups[group].cents != 0 || groups[group].quantity_milli != 0) return true;
    }
    return false;
}

void mix_views_fill_hours(rows *builder, const void *subject) {
    const mix_views_run *run = subject;
    uint32_t shown = 0;
    rows_begin(builder, MIX_VIEWS_SHAPE_LINE);
    rows_literal(builder, "Sales per hour, ");
    mix_views_put_range(builder, &run->query);
    rows_literal(builder, ": total ");
    words_put_euro(builder, MIX_VIEWS_KEY_CENTS, group_total(run->scratch->totals.groups));
    rows_literal(builder, "\n");
    for (uint32_t step = 0; step < MIX_VIEWS_HOURS; step++) {
        uint32_t hour = (step + NOON) % MIX_VIEWS_HOURS;
        if (!hour_sold(run->scratch->totals.hours[hour])) continue;
        put_hour(builder, run, hour);
        shown++;
    }
    put_none(builder, &run->scratch->totals, shown);
    put_gap(builder, &run->scratch->totals);
    put_left_out(builder, &run->scratch->totals);
}
