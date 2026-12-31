#include "lib/view/words/words.h"
#include "systems/trade/mix/mix_attend/src/mix_attend_part.h"

static void put_price(rows *builder, const mix_attend_run *run, const mix_attend_price *price) {
    rows_begin(builder, MIX_ATTEND_SHAPE_LINE);
    mix_attend_put_item(builder, mix_sales_item_at(run->book, price->item));
    rows_literal(builder, " at ");
    words_put_euro(builder, MIX_ATTEND_KEY_CENTS, price->unit_cents);
    rows_literal(builder, ": ");
    mix_attend_put_quantity(builder, price->quantity_milli);
    rows_literal(builder, " for ");
    words_put_euro(builder, MIX_ATTEND_KEY_CENTS, price->cents);
    mix_attend_put_each(builder, run, price);
    rows_literal(builder, "\n");
}

static void put_dropped(rows *builder, uint32_t lines) {
    if (lines == 0u) return;
    rows_begin(builder, MIX_ATTEND_SHAPE_LINE);
    rows_literal(builder, "Paid entry lines at further prices, counted in the totals only: ");
    rows_unsigned(builder, MIX_ATTEND_KEY_COUNT, lines);
    rows_literal(builder, "\n");
}

static void put_free(rows *builder, int64_t quantity_milli) {
    if (quantity_milli == 0) return;
    rows_begin(builder, MIX_ATTEND_SHAPE_LINE);
    rows_literal(builder, "Other free lines: ");
    mix_attend_put_quantity(builder, quantity_milli);
    rows_literal(builder, "\n");
}

static void put_head(rows *builder, const mix_attend_run *run) {
    rows_begin(builder, MIX_ATTEND_SHAPE_LINE);
    rows_literal(builder, "Attendance, ");
    mix_attend_put_range(builder, &run->query);
    if (run->query.hour_given != 0u) {
        rows_literal(builder, ", hour ");
        rows_unsigned(builder, MIX_ATTEND_KEY_COUNT, run->query.hour);
    }
    rows_literal(builder, ": ");
    mix_attend_put_visitors(builder, &run->scratch->totals.all);
    rows_literal(builder, "\n");
}

static void put_hour_free_note(rows *builder, const mix_attend_run *run) {
    uint16_t people = 0;
    if (run->query.hour_given == 0u) return;
    people = mix_free_people_on(run->free_book, run->query.first);
    if (people == 0u) return;
    rows_begin(builder, MIX_ATTEND_SHAPE_LINE);
    rows_literal(builder, "Free entrances entered by hand (");
    rows_unsigned(builder, MIX_ATTEND_KEY_COUNT, people);
    rows_literal(builder, ") are not shown by the hour.\n");
}

void mix_attend_fill_night(rows *builder, const void *subject) {
    const mix_attend_run *run = subject;
    const mix_attend_totals *totals = &run->scratch->totals;
    put_head(builder, run);
    put_hour_free_note(builder, run);
    mix_attend_put_rule(builder, run);
    mix_attend_put_scheme(builder, run);
    for (uint32_t place = 0; place < totals->price_count; place++) put_price(builder, run, &totals->prices[place]);
    put_dropped(builder, totals->prices_dropped);
    put_free(builder, totals->all.free_milli);
    rows_begin(builder, MIX_ATTEND_SHAPE_LINE);
    rows_literal(builder, "Sales: ");
    mix_attend_put_sums(builder, &totals->all, true);
    mix_attend_put_discount(builder, totals->all.discount_cents);
    mix_attend_put_gone(builder, totals->all.lines_gone);
    mix_attend_put_paid_only(builder, totals->all.paid_only);
}

static void put_line(rows *builder, const char *label, int32_t night, const mix_attend_sums *sums) {
    rows_begin(builder, MIX_ATTEND_SHAPE_LINE);
    if (label != NULL) rows_literal(builder, label);
    else words_put_date(builder, MIX_ATTEND_KEY_DAY, night);
    rows_literal(builder, ": ");
    mix_attend_put_visitors(builder, sums);
    rows_literal(builder, "; ");
    mix_attend_put_sums(builder, sums, false);
}

static void put_more(rows *builder, int32_t night) {
    rows_begin(builder, MIX_ATTEND_SHAPE_LINE);
    rows_literal(builder, "More: ask again from ");
    words_put_date(builder, MIX_ATTEND_KEY_DAY, night);
    rows_literal(builder, "; the total below covers every night.\n");
}

static bool put_nights(rows *builder, const mix_attend_run *run) {
    bool shown = false;
    for (int32_t night = run->query.first; night <= run->query.last; night++) {
        const mix_attend_sums *sums = &run->scratch->totals.nights[night - run->query.first];
        if (sums->receipts == 0u && sums->hand_free_milli == 0) continue;
        if (rows_shown(builder) > MIX_ATTEND_TEXT_STOP) {
            put_more(builder, night);
            return true;
        }
        put_line(builder, NULL, night, sums);
        shown = true;
    }
    return shown;
}

void mix_attend_fill_range(rows *builder, const void *subject) {
    const mix_attend_run *run = subject;
    const mix_attend_sums *all = &run->scratch->totals.all;
    rows_begin(builder, MIX_ATTEND_SHAPE_LINE);
    rows_literal(builder, "Attendance per night, ");
    mix_attend_put_range(builder, &run->query);
    rows_literal(builder, "\n");
    mix_attend_put_rule(builder, run);
    if (!put_nights(builder, run)) {
        rows_begin(builder, MIX_ATTEND_SHAPE_LINE);
        rows_literal(builder, all->paid_only == 0u ? "No sales.\n" : "No sales detail.\n");
        mix_attend_put_paid_only(builder, all->paid_only);
        return;
    }
    put_line(builder, "Total", 0, all);
    mix_attend_put_plain_nights(builder, run);
    mix_attend_put_discount(builder, all->discount_cents);
    mix_attend_put_gone(builder, all->lines_gone);
    mix_attend_put_paid_only(builder, all->paid_only);
}

static const mix_sales_item *item_of_pos(const mix_sales_book *book, uint32_t pos_id) {
    for (uint32_t index = 0; index < book->item_count && index < MIX_SALES_ITEMS; index++) {
        if (book->items[index].pos_id == pos_id) return &book->items[index];
    }
    return NULL;
}

static void put_product(rows *builder, const mix_sales_book *book, uint32_t pos_id) {
    const mix_sales_item *item = item_of_pos(book, pos_id);
    rows_unsigned(builder, MIX_ATTEND_KEY_COUNT, pos_id);
    if (item == NULL) {
        rows_literal(builder, " (not in the menu)");
        return;
    }
    rows_literal(builder, " ");
    mix_attend_put_item(builder, item);
}

void mix_attend_fill_set(rows *builder, const void *subject) {
    const mix_attend_run *run = subject;
    rows_begin(builder, MIX_ATTEND_SHAPE_LINE);
    if (run->wanted.count == 0u) {
        rows_literal(builder, "Entry products: the list is empty; the attendance views count the category ");
        mix_attend_put_category(builder);
        rows_literal(builder, " alone.\n");
        return;
    }
    rows_literal(builder, "Entry products set: ");
    for (uint32_t place = 0; place < run->wanted.count && place < MIX_ENTRIES_MAX; place++) {
        if (place > 0u) rows_literal(builder, ", ");
        put_product(builder, run->book, run->wanted.pos_ids[place]);
    }
    rows_literal(builder, ". The attendance views count them with the category ");
    mix_attend_put_category(builder);
    rows_literal(builder, ".\n");
}
