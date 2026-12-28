#include <string.h>

#include "lib/base/core/buf.h"
#include "lib/view/words/words.h"
#include "systems/trade/mix/mix_views/src/mix_views_sheet_part.h"

enum { FIRST_NIGHT = 10957, LAST_NIGHT = 47481, NAME_BYTES = 80, QUANTITY_BYTES = 32, MILLI_PER_CENT = 10, MILLI_PER_UNIT = 1000, CENT_TAIL = 3 };

static const char SOLD[] = " sold";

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

static void put_amounts(rows *builder, core_str_t name, core_str_t count, int64_t cents) {
    rows_text_data(builder, MIX_VIEWS_SHEET_KEY_NAME, name);
    rows_text_data(builder, MIX_VIEWS_SHEET_KEY_COUNT_WORDS, count);
    rows_cents_data(builder, MIX_VIEWS_SHEET_KEY_AMOUNT, cents);
}

static void put_line(rows *builder, core_str_t name, int64_t cents) {
    rows_begin(builder, MIX_VIEWS_SHEET_LINE);
    put_amounts(builder, name, (core_str_t){0}, cents);
}

static void put_note(rows *builder, const char *words) {
    rows_begin(builder, MIX_VIEWS_SHEET_NOTE);
    rows_text_data(builder, MIX_VIEWS_SHEET_KEY_TEXT, core_str_from_cstr(words));
}

static void put_groups(rows *builder, const mix_views_bar_read *read) {
    const mix_views_sum *sums = read->scratch->groups;
    uint32_t found = sort_sums(read, sums, MIX_VIEWS_GROUPS, by_group_name);
    int64_t rest = 0;
    for (uint32_t place = 0; place < found; place++) {
        uint32_t group = read->scratch->order[place];
        if (place >= read->groups_most) rest = mix_views_sheet_more(rest, sums[group].cents);
        else put_line(builder, group_name(read->book, group), sums[group].cents);
    }
    if (found > read->groups_most) {
        put_line(builder, core_str_from_cstr("Other groups"), rest);
    }
}

static core_str_t product_name(const mix_sales_book *book, uint32_t item, char place[NAME_BYTES]) {
    const mix_sales_item *found = mix_sales_item_at(book, item);
    core_buf_t buffer;
    if (found == NULL) return core_str_from_cstr("unknown product");
    if (found->name[0] != 0) return bounded(found->name, sizeof found->name);
    if (!core_buf_init(&buffer, place, NAME_BYTES)) return core_str_from_cstr("unknown product");
    core_buf_put_str(&buffer, core_str_from_cstr("inventory "));
    core_buf_put_str(&buffer, bounded(found->inventory, sizeof found->inventory));
    return core_buf_str(&buffer);
}

static void put_product_row(rows *builder, core_str_t name, const mix_views_sum *sum) {
    char place[QUANTITY_BYTES];
    size_t length = words_cents_text(sum->quantity_milli / MILLI_PER_CENT, place, sizeof place);
    if (sum->quantity_milli % MILLI_PER_UNIT == 0 && length > CENT_TAIL) length -= CENT_TAIL;
    memcpy(place + length, SOLD, sizeof SOLD - 1u);
    rows_begin(builder, MIX_VIEWS_SHEET_SELLER);
    put_amounts(builder, name, (core_str_t){.ptr = place, .len = length + sizeof SOLD - 1u}, sum->cents);
}

static void put_products(rows *builder, const mix_views_bar_read *read) {
    const mix_views_sum *sums = read->scratch->items;
    uint32_t found = sort_sums(read, sums, MIX_SALES_ITEMS + 1, by_number);
    mix_views_sum rest = {0};
    if (found > 0u) {
        rows_begin(builder, MIX_VIEWS_SHEET_BEST);
        rows_text_data(builder, MIX_VIEWS_SHEET_KEY_NAME, core_str_from_cstr("Best sellers"));
    }
    for (uint32_t place = 0; place < found; place++) {
        char name[NAME_BYTES];
        uint32_t item = read->scratch->order[place];
        if (place < read->products_most) {
            put_product_row(builder, product_name(read->book, item, name), &sums[item]);
            continue;
        }
        rest.cents = mix_views_sheet_more(rest.cents, sums[item].cents);
        rest.quantity_milli = mix_views_sheet_more(rest.quantity_milli, sums[item].quantity_milli);
    }
    if (found > read->products_most) put_product_row(builder, core_str_from_cstr("Other products"), &rest);
}

static void put_gap(rows *builder, const char *name, int64_t cents) {
    if (cents == 0) return;
    put_line(builder, core_str_from_cstr(name), cents);
}

static void put_gaps(rows *builder, const mix_views_bar_read *read) {
    const mix_views_bar_scratch *scratch = read->scratch;
    int64_t remainder = mix_views_sheet_less(read->bar_cents, scratch->income_cents);
    put_gap(builder, "Discounts", mix_views_sheet_less(0, scratch->discount_cents));
    put_gap(builder, "Receipts above their lines", scratch->above_cents);
    put_gap(builder, remainder < 0 ? "More sold than Money has" : "Not broken down", remainder);
}

static void put_sold(rows *builder, const mix_views_bar_read *read) {
    if (read->open) put_note(builder, "So far");
    put_groups(builder, read);
    put_gaps(builder, read);
    rows_begin(builder, MIX_VIEWS_SHEET_TOTAL);
    rows_text_data(builder, MIX_VIEWS_SHEET_KEY_NAME, core_str_from_cstr("Together"));
    rows_cents_data(builder, MIX_VIEWS_SHEET_KEY_AMOUNT, read->bar_cents);
    put_products(builder, read);
}

static bool none_at_the_bar(const mix_views_bar_read *read) {
    const mix_sales_night *night = mix_sales_night_of(read->book, read->night);
    return !read->money_unknown && read->bar_cents == 0 && night != NULL && night->receipts > 0u;
}

static void fill_bar(rows *builder, const void *subject) {
    const mix_views_bar_read *read = subject;
    char date[WORDS_DATE_BYTES + 1];
    char day[WORDS_DAY_BYTES];
    size_t length = words_date_text(read->night, date, sizeof date);
    rows_begin(builder, MIX_VIEWS_SHEET_NIGHT);
    rows_text_data(builder, MIX_VIEWS_SHEET_KEY_ID, (core_str_t){.ptr = date, .len = length});
    rows_text_data(builder, MIX_VIEWS_SHEET_KEY_DAY, (core_str_t){.ptr = day, .len = words_day_text(read->night, day, sizeof day)});
    if (!read->money_unknown && read->scratch->receipts_with_lines > 0u) {
        put_sold(builder, read);
        return;
    }
    if (!none_at_the_bar(read)) {
        put_note(builder, "What was sold is not known for this night.");
        return;
    }
    if (read->open) put_note(builder, "So far");
    put_note(builder, "Nothing was sold at the bar.");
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
