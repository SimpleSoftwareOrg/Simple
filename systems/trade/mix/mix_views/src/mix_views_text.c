#include <string.h>

#include "lib/view/words/words.h"
#include "systems/trade/mix/mix_views/src/mix_views_part.h"

enum { SHARE_SCALE = 10000, MILLI_PER_CENT = 10, MILLI_PER_UNIT = 1000 };

size_t mix_views_length(const char *text, size_t capacity) {
    size_t length = 0;
    while (length < capacity && text[length] != 0) length++;
    return length;
}

static core_str_t bounded(const char *text, size_t capacity) {
    return (core_str_t){.ptr = text, .len = mix_views_length(text, capacity)};
}

void mix_views_put_range(rows *builder, const mix_views_query *query) {
    if (query->first == query->last) {
        rows_literal(builder, "night of ");
        words_put_date(builder, MIX_VIEWS_KEY_DAY, query->first);
        return;
    }
    rows_literal(builder, "nights ");
    words_put_date(builder, MIX_VIEWS_KEY_DAY, query->first);
    rows_literal(builder, " to ");
    words_put_date(builder, MIX_VIEWS_KEY_DAY, query->last);
}

void mix_views_put_quantity(rows *builder, int64_t quantity_milli) {
    if (quantity_milli % MILLI_PER_UNIT == 0) rows_signed(builder, MIX_VIEWS_KEY_COUNT, quantity_milli / MILLI_PER_UNIT);
    else rows_cents(builder, MIX_VIEWS_KEY_COUNT, quantity_milli / MILLI_PER_CENT);
}

void mix_views_put_share(rows *builder, int64_t part, int64_t whole) {
    if (whole <= 0) return;
    rows_literal(builder, ", ");
    rows_cents(builder, MIX_VIEWS_KEY_COUNT, part * SHARE_SCALE / whole);
    rows_literal(builder, "%");
}

void mix_views_put_item(rows *builder, const mix_sales_book *book, uint32_t item) {
    const mix_sales_item *found = mix_sales_item_at(book, item);
    if (found == NULL) {
        rows_literal(builder, "unknown product");
        return;
    }
    if (found->name[0] != 0) {
        rows_text(builder, MIX_VIEWS_KEY_NAME, bounded(found->name, sizeof found->name));
        return;
    }
    rows_literal(builder, "inventory ");
    rows_text(builder, MIX_VIEWS_KEY_NAME, bounded(found->inventory, sizeof found->inventory));
}

void mix_views_put_group(rows *builder, const mix_sales_book *book, uint32_t group) {
    if (group >= MIX_SALES_CATEGORIES || group >= book->category_count || book->categories[group].name[0] == 0) {
        rows_literal(builder, "no category");
        return;
    }
    rows_text(builder, MIX_VIEWS_KEY_NAME, bounded(book->categories[group].name, sizeof book->categories[group].name));
}

void mix_views_put_sum(rows *builder, const mix_sales_book *book, uint32_t group, const mix_views_sum *sum) {
    mix_views_put_group(builder, book, group);
    rows_literal(builder, " ");
    mix_views_put_quantity(builder, sum->quantity_milli);
    rows_literal(builder, " for ");
    words_put_euro(builder, MIX_VIEWS_KEY_CENTS, sum->cents);
}

void mix_views_put_gone(rows *builder, uint32_t receipts) {
    if (receipts == 0u) return;
    rows_begin(builder, MIX_VIEWS_SHAPE_LINE);
    rows_literal(builder, "Lines no longer kept for ");
    rows_unsigned(builder, MIX_VIEWS_KEY_COUNT, receipts);
    rows_literal(builder, receipts == 1u ? " receipt; the sums leave them out.\n" : " receipts; the sums leave them out.\n");
}

void mix_views_put_more(rows *builder, uint32_t receipts) {
    if (receipts == 0u) return;
    rows_begin(builder, MIX_VIEWS_SHAPE_LINE);
    rows_unsigned(builder, MIX_VIEWS_KEY_COUNT, receipts);
    rows_literal(builder, receipts == 1u ? " receipt has" : " receipts have");
    rows_literal(builder, " more lines than were read; the sums miss those lines.\n");
}

void mix_views_put_paid_only(rows *builder, uint32_t receipts) {
    if (receipts == 0u) return;
    rows_begin(builder, MIX_VIEWS_SHAPE_LINE);
    rows_unsigned(builder, MIX_VIEWS_KEY_COUNT, receipts);
    rows_literal(builder, receipts == 1u ? " receipt has" : " receipts have");
    rows_literal(builder, " a payment but no lines read; not in these sums.\n");
}
