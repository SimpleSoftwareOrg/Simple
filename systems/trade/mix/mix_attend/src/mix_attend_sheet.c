#include "lib/view/words/words.h"
#include "systems/trade/mix/mix_attend/src/mix_attend_sheet_part.h"

enum { FIRST_NIGHT = 10957, LAST_NIGHT = 47481, MILLI_PER_CENT = 10 };

static core_str_t bounded(const char *text, size_t capacity) {
    size_t length = 0;
    while (length < capacity && text[length] != 0) length++;
    return (core_str_t){.ptr = text, .len = length};
}

static int64_t whole_hundredths(int64_t quantity_milli) {
    return quantity_milli - quantity_milli % MILLI_PER_CENT;
}

static void put_text(rows *builder, uint8_t key, core_str_t text) {
    if (text.len > 0) rows_text_data(builder, key, text);
}

static void put_milli(rows *builder, uint8_t key, int64_t quantity_milli) {
    rows_signed_data(builder, key, whole_hundredths(quantity_milli));
}

static void put_name(rows *builder, const mix_sales_item *item) {
    if (item == NULL) return;
    if (item->name[0] != 0) put_text(builder, MIX_ATTEND_SHEET_KEY_NAME, bounded(item->name, sizeof item->name));
    else put_text(builder, MIX_ATTEND_SHEET_KEY_INVENTORY, bounded(item->inventory, sizeof item->inventory));
}

static bool sold_something(const mix_attend_price *price) {
    return price->cents != 0 || price->quantity_milli != 0;
}

static void sort_by_money(mix_attend_door_scratch *scratch) {
    for (uint32_t index = 1; index < scratch->price_count; index++) {
        mix_attend_price moved = scratch->prices[index];
        uint32_t place = index;
        for (; place > 0u && scratch->prices[place - 1u].cents < moved.cents; place--) {
            scratch->prices[place] = scratch->prices[place - 1u];
        }
        scratch->prices[place] = moved;
    }
}

static void put_tickets(rows *builder, const mix_attend_door_read *read) {
    const mix_attend_door_scratch *scratch = read->scratch;
    uint32_t shown = 0;
    for (uint32_t index = 0; index < scratch->price_count && shown < MIX_ATTEND_SHEET_TICKETS; index++) {
        const mix_attend_price *price = &scratch->prices[index];
        if (!sold_something(price)) continue;
        rows_begin(builder, MIX_ATTEND_SHEET_TICKET);
        put_name(builder, mix_sales_item_at(read->book, price->item));
        rows_cents_data(builder, MIX_ATTEND_SHEET_KEY_UNIT, price->unit_cents);
        put_milli(builder, MIX_ATTEND_SHEET_KEY_MILLI, price->quantity_milli);
        rows_cents_data(builder, MIX_ATTEND_SHEET_KEY_CENTS, price->cents);
        shown++;
    }
}

static uint32_t first_unlisted(const mix_attend_door_scratch *scratch) {
    uint32_t shown = 0;
    uint32_t index = 0;
    for (; index < scratch->price_count && shown < MIX_ATTEND_SHEET_TICKETS; index++) shown += sold_something(&scratch->prices[index]) ? 1u : 0u;
    return index;
}

static void put_other_tickets(rows *builder, const mix_attend_door_scratch *scratch) {
    int64_t cents = scratch->sums.rest_cents;
    int64_t milli = scratch->sums.rest_milli;
    bool some = scratch->sums.rest_lines > 0u;
    for (uint32_t index = first_unlisted(scratch); index < scratch->price_count; index++) {
        some = some || sold_something(&scratch->prices[index]);
        cents = mix_attend_sheet_more(cents, scratch->prices[index].cents);
        milli = mix_attend_sheet_more(milli, scratch->prices[index].quantity_milli);
    }
    if (!some) return;
    rows_cents_data(builder, MIX_ATTEND_SHEET_KEY_OTHER_TICKETS, cents);
    put_milli(builder, MIX_ATTEND_SHEET_KEY_OTHER_TICKETS_MILLI, milli);
}

static void put_amounts(rows *builder, const mix_attend_door_sums *sums) {
    rows_unsigned_data(builder, MIX_ATTEND_SHEET_KEY_HAS_LINES, sums->receipts_with_lines > 0u);
    rows_cents_data(builder, MIX_ATTEND_SHEET_KEY_RECEIPTS, sums->income_cents);
    rows_cents_data(builder, MIX_ATTEND_SHEET_KEY_NOT_TICKETS, sums->other_lines_cents);
    rows_cents_data(builder, MIX_ATTEND_SHEET_KEY_DISCOUNT, sums->discount_cents);
    rows_cents_data(builder, MIX_ATTEND_SHEET_KEY_ABOVE, sums->above_cents);
}

static bool counts_known(const mix_attend_door_sums *sums) {
    return sums->receipts_with_lines > 0u || sums->entry_lines > 0u;
}

static bool no_free_entry_known(const mix_attend_door_sums *sums) {
    return sums->visitors.comps_most_milli == 0 && (sums->lines_gone > 0u || sums->paid_only > 0u);
}

static void put_hand_free(rows *builder, const mix_attend_door_read *read, bool known) {
    const mix_free_night *found = mix_free_night_of(read->free_book, read->night);
    uint16_t people = found == NULL ? 0u : found->people;
    if (!known && people == 0u) return;
    rows_unsigned_data(builder, MIX_ATTEND_SHEET_KEY_HAND_FREE, people);
    if (found != NULL) put_text(builder, MIX_ATTEND_SHEET_KEY_HAND_FREE_REASON, bounded(found->reason, MIX_FREE_REASON_MAX));
}

static bool no_door_said(const mix_attend_door_read *read) {
    const mix_attend_door_sums *sums = &read->scratch->sums;
    bool nothing_sold = sums->night_receipts > 0u || sums->visitors.hand_free_milli > 0;
    return read->door_cents == 0 && nothing_sold && sums->lines_gone == 0u && sums->paid_only == 0u;
}

static void put_counts(rows *builder, const mix_attend_door_read *read) {
    const mix_attend_door_sums *sums = &read->scratch->sums;
    const mix_attend_sums *visitors = &sums->visitors;
    bool counted = counts_known(sums);
    if (!counted && visitors->hand_free_milli == 0) return;
    if (counted && !no_free_entry_known(sums)) {
        put_milli(builder, MIX_ATTEND_SHEET_KEY_FREE, visitors->comps_milli);
        put_milli(builder, MIX_ATTEND_SHEET_KEY_FREE_MOST, visitors->comps_most_milli);
    }
    put_milli(builder, MIX_ATTEND_SHEET_KEY_VISITORS, visitors->paid_milli + visitors->comps_milli + visitors->hand_free_milli);
    if (!counted && (read->money_unknown || !no_door_said(read))) return;
    put_milli(builder, MIX_ATTEND_SHEET_KEY_VISITORS_MOST,
              visitors->paid_most_milli + visitors->comps_most_milli + visitors->hand_free_milli);
}

static const char *scheme_state(const mix_scheme_pick *pick) {
    if (pick->entry != NULL) return "set";
    return pick->source == MIX_SCHEME_TWO_SERIES ? "two_series" : "none";
}

static void put_elsewhere(rows *builder, const mix_attend_door_sums *sums) {
    rows_unsigned_data(builder, MIX_ATTEND_SHEET_KEY_NO_LINES, (uint64_t)sums->lines_gone + sums->paid_only);
    rows_cents_data(builder, MIX_ATTEND_SHEET_KEY_AT_BAR, sums->bar_cents);
    put_milli(builder, MIX_ATTEND_SHEET_KEY_AT_BAR_MILLI, sums->bar_milli);
    rows_cents_data(builder, MIX_ATTEND_SHEET_KEY_AT_TILL, sums->till_cents);
    put_milli(builder, MIX_ATTEND_SHEET_KEY_AT_TILL_MILLI, sums->till_milli);
}

static void put_door(rows *builder, const mix_attend_door_read *read) {
    const mix_attend_door_scratch *scratch = read->scratch;
    put_amounts(builder, &scratch->sums);
    put_other_tickets(builder, scratch);
    put_hand_free(builder, read, true);
    put_counts(builder, read);
    rows_text_data(builder, MIX_ATTEND_SHEET_KEY_SCHEME, core_str_from_cstr(scheme_state(&scratch->pick)));
    put_elsewhere(builder, &scratch->sums);
    put_tickets(builder, read);
}

static void fill_door(rows *builder, const void *subject) {
    const mix_attend_door_read *read = subject;
    char date[WORDS_DATE_BYTES + 1];
    bool known = !read->money_unknown && (counts_known(&read->scratch->sums) || no_door_said(read));
    rows_begin(builder, MIX_ATTEND_SHEET_NIGHT);
    rows_text_data(builder, MIX_ATTEND_SHEET_KEY_ID, (core_str_t){.ptr = date, .len = words_date_text(read->night, date, sizeof date)});
    rows_signed_data(builder, MIX_ATTEND_SHEET_KEY_DAY, read->night);
    rows_unsigned_data(builder, MIX_ATTEND_SHEET_KEY_FINAL, !read->open);
    rows_text_data(builder, MIX_ATTEND_SHEET_KEY_SOLD, core_str_from_cstr(known ? "known" : "unknown"));
    if (!read->money_unknown) rows_cents_data(builder, MIX_ATTEND_SHEET_KEY_DOOR, read->door_cents);
    if (known) {
        put_door(builder, read);
    } else {
        put_hand_free(builder, read, false);
        put_counts(builder, read);
    }
}

static bool asked_well(const mix_attend_door_read *read) {
    if (read == NULL || read->book == NULL || read->entries == NULL) return false;
    if (read->schemes == NULL || read->free_book == NULL || read->scratch == NULL) return false;
    return read->night >= FIRST_NIGHT && read->night <= LAST_NIGHT;
}

bool mix_attend_door_collect(const mix_attend_door_read *read, unsigned char *place, uint32_t capacity, uint32_t *bytes) {
    if (bytes == NULL) return false;
    *bytes = 0;
    if (place == NULL || !asked_well(read)) return false;
    mix_attend_sheet_scan(read);
    sort_by_money(read->scratch);
    rows_reply reply = {.fill = fill_door, .subject = read};
    return rows_collect(&reply, place, capacity, bytes);
}
