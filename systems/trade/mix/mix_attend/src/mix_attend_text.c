#include "lib/view/words/words.h"
#include "systems/trade/mix/mix_attend/src/mix_attend_part.h"

enum { MILLI_PER_UNIT = 1000, MILLI_PER_CENT = 10, HUNDREDTHS_MILLI = 100000 };

static size_t bounded_length(const char *text, size_t capacity) {
    size_t length = 0;
    while (length < capacity && text[length] != 0) length++;
    return length;
}

static core_str_t bounded(const char *text, size_t capacity) {
    return (core_str_t){.ptr = text, .len = bounded_length(text, capacity)};
}

void mix_attend_put_range(rows *builder, const mix_attend_query *query) {
    if (query->first == query->last) {
        rows_literal(builder, "night of ");
        words_put_date(builder, MIX_ATTEND_KEY_DAY, query->first);
        return;
    }
    rows_literal(builder, "nights ");
    words_put_date(builder, MIX_ATTEND_KEY_DAY, query->first);
    rows_literal(builder, " to ");
    words_put_date(builder, MIX_ATTEND_KEY_DAY, query->last);
}

void mix_attend_put_quantity(rows *builder, int64_t quantity_milli) {
    if (quantity_milli % MILLI_PER_UNIT == 0) rows_signed(builder, MIX_ATTEND_KEY_COUNT, quantity_milli / MILLI_PER_UNIT);
    else rows_cents(builder, MIX_ATTEND_KEY_COUNT, quantity_milli / MILLI_PER_CENT);
}

void mix_attend_put_item(rows *builder, const mix_sales_item *item) {
    if (item == NULL) {
        rows_literal(builder, "unknown product");
        return;
    }
    if (item->name[0] != 0) {
        rows_text(builder, MIX_ATTEND_KEY_NAME, bounded(item->name, sizeof item->name));
        return;
    }
    rows_literal(builder, "inventory ");
    rows_text(builder, MIX_ATTEND_KEY_NAME, bounded(item->inventory, sizeof item->inventory));
}

static void put_span(rows *builder, int64_t least_milli, int64_t most_milli) {
    mix_attend_put_quantity(builder, least_milli);
    if (least_milli == most_milli) return;
    rows_literal(builder, " to ");
    mix_attend_put_quantity(builder, most_milli);
}

static int64_t least_visitors(const mix_attend_sums *sums) {
    return sums->paid_milli + sums->comps_milli + sums->hand_free_milli;
}

static int64_t most_visitors(const mix_attend_sums *sums) {
    return sums->paid_most_milli + sums->comps_most_milli + sums->hand_free_milli;
}

void mix_attend_put_visitors(rows *builder, const mix_attend_sums *sums) {
    int64_t most = most_visitors(sums);
    put_span(builder, least_visitors(sums), most);
    rows_literal(builder, most == MILLI_PER_UNIT ? " visitor (" : " visitors (");
    put_span(builder, sums->paid_milli, sums->paid_most_milli);
    rows_literal(builder, " paid, ");
    put_span(builder, sums->comps_milli, sums->comps_most_milli);
    rows_literal(builder, sums->comps_most_milli == MILLI_PER_UNIT ? " comp" : " comps");
    if (sums->hand_free_milli > 0) {
        rows_literal(builder, ", ");
        mix_attend_put_quantity(builder, sums->hand_free_milli);
        rows_literal(builder, " free entered by hand");
    }
    rows_literal(builder, ")");
}

static void put_share(rows *builder, const mix_attend_sums *sums, int64_t cents) {
    int64_t least = cents * MILLI_PER_UNIT / most_visitors(sums);
    int64_t most = cents * MILLI_PER_UNIT / least_visitors(sums);
    if (least != most) {
        words_put_euro(builder, MIX_ATTEND_KEY_CENTS, least);
        rows_literal(builder, " to ");
    }
    words_put_euro(builder, MIX_ATTEND_KEY_CENTS, most);
}

static void put_per_visitor(rows *builder, const mix_attend_sums *sums, bool with_receipts) {
    int64_t receipts = sums->receipts * (int64_t)HUNDREDTHS_MILLI;
    int64_t visitors = least_visitors(sums);
    if (visitors <= 0 || most_visitors(sums) <= 0) {
        rows_literal(builder, "no visitors");
        return;
    }
    rows_literal(builder, "per visitor income ");
    put_share(builder, sums, sums->income_cents);
    rows_literal(builder, ", bar ");
    put_share(builder, sums, sums->bar_cents);
    if (!with_receipts) return;
    rows_literal(builder, ", receipts ");
    if (visitors != most_visitors(sums)) {
        rows_cents(builder, MIX_ATTEND_KEY_COUNT, receipts / most_visitors(sums));
        rows_literal(builder, " to ");
    }
    rows_cents(builder, MIX_ATTEND_KEY_COUNT, receipts / visitors);
}

void mix_attend_put_sums(rows *builder, const mix_attend_sums *sums, bool with_receipts) {
    rows_literal(builder, "income ");
    words_put_euro(builder, MIX_ATTEND_KEY_CENTS, sums->income_cents);
    rows_literal(builder, ", bar ");
    words_put_euro(builder, MIX_ATTEND_KEY_CENTS, sums->bar_cents);
    rows_literal(builder, ", ");
    rows_unsigned(builder, MIX_ATTEND_KEY_COUNT, sums->receipts);
    rows_literal(builder, sums->receipts == 1u ? " receipt; " : " receipts; ");
    put_per_visitor(builder, sums, with_receipts);
    rows_literal(builder, "\n");
}

void mix_attend_put_discount(rows *builder, int64_t cents) {
    if (cents == 0) return;
    rows_begin(builder, MIX_ATTEND_SHAPE_LINE);
    rows_literal(builder, "Discounts: ");
    words_put_euro(builder, MIX_ATTEND_KEY_CENTS, cents);
    rows_literal(builder, ", already taken off the income.\n");
}

void mix_attend_put_gone(rows *builder, uint32_t receipts) {
    if (receipts == 0u) return;
    rows_begin(builder, MIX_ATTEND_SHAPE_LINE);
    rows_literal(builder, "Lines no longer kept for ");
    rows_unsigned(builder, MIX_ATTEND_KEY_COUNT, receipts);
    rows_literal(builder, receipts == 1u ? " receipt; the sums leave them out.\n" : " receipts; the sums leave them out.\n");
}

void mix_attend_put_paid_only(rows *builder, uint32_t receipts) {
    if (receipts == 0u) return;
    rows_begin(builder, MIX_ATTEND_SHAPE_LINE);
    rows_unsigned(builder, MIX_ATTEND_KEY_COUNT, receipts);
    rows_literal(builder, receipts == 1u ? " receipt has" : " receipts have");
    rows_literal(builder, " a payment but no lines read; not in these sums.\n");
}
