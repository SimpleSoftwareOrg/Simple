#include <string.h>

#include "systems/trade/mix/mix_attend/src/mix_attend_part.h"

static const char entry_category[] = "\xd0\x92\xd1\x85\xd0\xbe\xd0\xb4";

bool mix_attend_well_formed(const mix_entries_set *event) {
    if (event->count > MIX_ENTRIES_MAX) return false;
    for (uint32_t place = 0; place < event->count; place++) {
        if (event->pos_ids[place] == 0u) return false;
        for (uint32_t other = 0; other < place; other++) {
            if (event->pos_ids[other] == event->pos_ids[place]) return false;
        }
    }
    return true;
}

void mix_attend_entries_on_entries_set(mix_attend_book *book, const ev_head *head, const mix_entries_set *event) {
    if (!mix_attend_well_formed(event)) return;
    memset(book->pos_ids, 0, sizeof book->pos_ids);
    memcpy(book->pos_ids, event->pos_ids, event->count * sizeof event->pos_ids[0]);
    book->count = event->count;
    book->set_us = head->time_us;
    if (book->sets < UINT32_MAX) book->sets++;
}

static bool named_entry(const mix_sales_category *category) {
    size_t length = sizeof entry_category - 1u;
    return memcmp(category->name, entry_category, length) == 0 && category->name[length] == 0;
}

static bool in_entry_category(const mix_sales_book *book, uint32_t group) {
    if (group == 0u) return false;
    for (uint32_t slot = 0; slot < book->category_count && slot < MIX_SALES_CATEGORIES; slot++) {
        if (book->categories[slot].group == group && named_entry(&book->categories[slot])) return true;
    }
    return false;
}

static bool listed(const mix_attend_book *entries, uint32_t pos_id) {
    for (uint32_t place = 0; place < entries->count && place < MIX_ENTRIES_MAX; place++) {
        if (entries->pos_ids[place] == pos_id) return true;
    }
    return false;
}

static bool is_entry(const mix_sales_book *book, const mix_attend_book *entries, const mix_sales_item *item) {
    if (item->pos_id != 0u && listed(entries, item->pos_id)) return true;
    for (uint32_t place = 0; place < MIX_SALES_GROUPS; place++) {
        if (in_entry_category(book, item->groups[place])) return true;
    }
    return false;
}

void mix_attend_mark_entries(const mix_sales_book *book, const mix_attend_book *entries, uint8_t marks[MIX_SALES_ITEMS + 1]) {
    memset(marks, 0, MIX_SALES_ITEMS + 1u);
    for (uint32_t item = 1; item <= book->item_count && item <= MIX_SALES_ITEMS; item++) {
        if (is_entry(book, entries, &book->items[item - 1u])) marks[item] = 1;
    }
}

uint32_t mix_attend_marked(const uint8_t marks[MIX_SALES_ITEMS + 1]) {
    uint32_t found = 0;
    for (uint32_t item = 0; item <= MIX_SALES_ITEMS; item++) found += marks[item];
    return found;
}

void mix_attend_mark(mix_attend_run *run) {
    mix_attend_mark_entries(run->book, run->entries, run->scratch->totals.entry);
    run->scratch->totals.entry_count = mix_attend_marked(run->scratch->totals.entry);
}

void mix_attend_put_category(rows *builder) {
    rows_text(builder, MIX_ATTEND_KEY_NAME, (core_str_t){.ptr = entry_category, .len = sizeof entry_category - 1u});
}

void mix_attend_put_rule(rows *builder, const mix_attend_run *run) {
    uint32_t found = run->scratch->totals.entry_count;
    uint32_t listed_count = run->entries->count;
    rows_begin(builder, MIX_ATTEND_SHAPE_LINE);
    rows_literal(builder, found == 0u ? "No entry product is known: no product is in the category " : "Entry products: the category ");
    mix_attend_put_category(builder);
    if (found == 0u) {
        rows_literal(builder, ", and none set with set_sales_entries is in the menu.\n");
        return;
    }
    if (listed_count > 0u) {
        rows_literal(builder, " plus ");
        rows_unsigned(builder, MIX_ATTEND_KEY_COUNT, listed_count);
        rows_literal(builder, " set with set_sales_entries");
    }
    rows_literal(builder, ": ");
    rows_unsigned(builder, MIX_ATTEND_KEY_COUNT, found);
    rows_literal(builder, found == 1u ? " product.\n" : " products.\n");
}
