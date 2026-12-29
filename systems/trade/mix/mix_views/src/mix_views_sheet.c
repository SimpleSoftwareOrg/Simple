#include <string.h>

#include "lib/view/words/words.h"
#include "systems/trade/mix/mix_views/src/mix_views_sheet_part.h"

enum { FIRST_NIGHT = 10957, LAST_NIGHT = 47481, MILLI_PER_CENT = 10 };

typedef int (*sheet_name_order)(const mix_views_bar_read *read, uint32_t first, uint32_t second);

static core_str_t bounded(const char *text, size_t capacity) {
    size_t length = 0;
    while (length < capacity && text[length] != 0) length++;
    return (core_str_t){.ptr = text, .len = length};
}

static core_str_t group_name(const mix_sales_book *book, uint32_t group) {
    if (group >= MIX_SALES_CATEGORIES) return core_str_from_cstr("No group");
    return bounded(book->categories[group].name, sizeof book->categories[group].name);
}

static int by_group_name(const mix_views_bar_read *read, uint32_t first, uint32_t second) {
    core_str_t one = group_name(read->book, first);
    core_str_t other = group_name(read->book, second);
    size_t shared = one.len < other.len ? one.len : other.len;
    int order = memcmp(one.ptr, other.ptr, shared);
    if (order != 0) return order;
    if (one.len == other.len) return first < second ? -1 : 1;
    return one.len < other.len ? -1 : 1;
}

static int by_number(const mix_views_bar_read *read, uint32_t first, uint32_t second) {
    (void)read;
    return first < second ? -1 : 1;
}

static uint32_t sort_sums(const mix_views_bar_read *read, const mix_views_sum *sums, uint32_t count, sheet_name_order tie) {
    uint32_t *order = read->scratch->order;
    uint32_t found = 0;
    for (uint32_t index = 0; index < count; index++) {
        uint32_t place = found;
        if (sums[index].cents == 0 && sums[index].quantity_milli == 0) continue;
        for (; place > 0u; place--) {
            uint32_t before = order[place - 1u];
            if (sums[before].cents > sums[index].cents) break;
            if (sums[before].cents == sums[index].cents && tie(read, before, index) < 0) break;
            order[place] = before;
        }
        order[place] = index;
        found++;
    }
    return found;
}

static int64_t whole_hundredths(int64_t quantity_milli) {
    return quantity_milli - quantity_milli % MILLI_PER_CENT;
}

static void put_text(rows *builder, uint8_t key, core_str_t text) {
    if (text.len > 0) rows_text_data(builder, key, text);
}

static void put_groups(rows *builder, const mix_views_bar_read *read, uint32_t found) {
    const mix_views_sum *sums = read->scratch->groups;
    for (uint32_t place = 0; place < found && place < read->groups_most; place++) {
        uint32_t group = read->scratch->order[place];
        rows_begin(builder, MIX_VIEWS_SHEET_GROUP);
        if (group < MIX_SALES_CATEGORIES) put_text(builder, MIX_VIEWS_SHEET_KEY_NAME, group_name(read->book, group));
        rows_cents_data(builder, MIX_VIEWS_SHEET_KEY_CENTS, sums[group].cents);
    }
}

static void put_product_name(rows *builder, const mix_sales_item *item) {
    if (item == NULL) return;
    if (item->name[0] != 0) put_text(builder, MIX_VIEWS_SHEET_KEY_NAME, bounded(item->name, sizeof item->name));
    else put_text(builder, MIX_VIEWS_SHEET_KEY_INVENTORY, bounded(item->inventory, sizeof item->inventory));
}

static void put_products(rows *builder, const mix_views_bar_read *read, uint32_t found) {
    const mix_views_sum *sums = read->scratch->items;
    for (uint32_t place = 0; place < found && place < read->products_most; place++) {
        uint32_t item = read->scratch->order[place];
        rows_begin(builder, MIX_VIEWS_SHEET_PRODUCT);
        put_product_name(builder, mix_sales_item_at(read->book, item));
        rows_signed_data(builder, MIX_VIEWS_SHEET_KEY_MILLI, whole_hundredths(sums[item].quantity_milli));
        rows_cents_data(builder, MIX_VIEWS_SHEET_KEY_CENTS, sums[item].cents);
    }
}

static mix_views_sum rest_of(const mix_views_bar_read *read, const mix_views_sum *sums, uint32_t from, uint32_t found) {
    mix_views_sum rest = {0};
    for (uint32_t place = from; place < found; place++) {
        const mix_views_sum *sum = &sums[read->scratch->order[place]];
        rest.cents = mix_views_sheet_more(rest.cents, sum->cents);
        rest.quantity_milli = mix_views_sheet_more(rest.quantity_milli, sum->quantity_milli);
    }
    return rest;
}

static void put_sold(rows *builder, const mix_views_bar_read *read) {
    const mix_views_bar_scratch *scratch = read->scratch;
    rows_cents_data(builder, MIX_VIEWS_SHEET_KEY_RECEIPTS, scratch->income_cents);
    rows_cents_data(builder, MIX_VIEWS_SHEET_KEY_DISCOUNT, scratch->discount_cents);
    rows_cents_data(builder, MIX_VIEWS_SHEET_KEY_ABOVE, scratch->above_cents);
    uint32_t groups = sort_sums(read, scratch->groups, MIX_VIEWS_GROUPS, by_group_name);
    if (groups > read->groups_most) {
        mix_views_sum rest = rest_of(read, scratch->groups, read->groups_most, groups);
        rows_cents_data(builder, MIX_VIEWS_SHEET_KEY_OTHER_GROUPS, rest.cents);
    }
    uint32_t products = sort_sums(read, scratch->items, MIX_SALES_ITEMS + 1, by_number);
    if (products > read->products_most) {
        mix_views_sum rest = rest_of(read, scratch->items, read->products_most, products);
        rows_cents_data(builder, MIX_VIEWS_SHEET_KEY_OTHER_PRODUCTS, rest.cents);
        rows_signed_data(builder, MIX_VIEWS_SHEET_KEY_OTHER_PRODUCTS_MILLI, whole_hundredths(rest.quantity_milli));
    }
    put_products(builder, read, products);
    put_groups(builder, read, sort_sums(read, scratch->groups, MIX_VIEWS_GROUPS, by_group_name));
}

static bool none_at_the_bar(const mix_views_bar_read *read) {
    const mix_sales_night *night = mix_sales_night_of(read->book, read->night);
    return !read->money_unknown && read->bar_cents == 0 && night != NULL && night->receipts > 0u;
}

static const char *sold_state(const mix_views_bar_read *read) {
    if (!read->money_unknown && read->scratch->receipts_with_lines > 0u) return "known";
    return none_at_the_bar(read) ? "none" : "unknown";
}

static void fill_bar(rows *builder, const void *subject) {
    const mix_views_bar_read *read = subject;
    char date[WORDS_DATE_BYTES + 1];
    const char *sold = sold_state(read);
    rows_begin(builder, MIX_VIEWS_SHEET_NIGHT);
    rows_text_data(builder, MIX_VIEWS_SHEET_KEY_ID, (core_str_t){.ptr = date, .len = words_date_text(read->night, date, sizeof date)});
    rows_signed_data(builder, MIX_VIEWS_SHEET_KEY_DAY, read->night);
    rows_unsigned_data(builder, MIX_VIEWS_SHEET_KEY_FINAL, !read->open);
    rows_text_data(builder, MIX_VIEWS_SHEET_KEY_SOLD, core_str_from_cstr(sold));
    if (!read->money_unknown) rows_cents_data(builder, MIX_VIEWS_SHEET_KEY_BAR, read->bar_cents);
    if (core_str_eq(core_str_from_cstr(sold), core_str_from_cstr("known"))) put_sold(builder, read);
}

static bool asked_well(const mix_views_bar_read *read) {
    if (read == NULL || read->book == NULL || read->scratch == NULL) return false;
    if (read->night < FIRST_NIGHT || read->night > LAST_NIGHT) return false;
    if (read->groups_most == 0u || read->groups_most > MIX_VIEWS_SHEET_MOST) return false;
    return read->products_most > 0u && read->products_most <= MIX_VIEWS_SHEET_MOST;
}

bool mix_views_bar_collect(const mix_views_bar_read *read, unsigned char *place, uint32_t capacity, uint32_t *bytes) {
    if (bytes == NULL) return false;
    *bytes = 0;
    if (place == NULL || !asked_well(read)) return false;
    mix_views_sheet_scan(read);
    rows_reply reply = {.fill = fill_bar, .subject = read};
    return rows_collect(&reply, place, capacity, bytes);
}
