#include "lib/base/core/buf.h"
#include "lib/view/words/words.h"
#include "systems/trade/mix/mix_attend/src/mix_attend_sheet_part.h"

enum { FIRST_NIGHT = 10957, LAST_NIGHT = 47481, NAME_BYTES = 128, NUMBER_BYTES = 32, SENTENCE_BYTES = 160 };
enum { MILLI_PER_CENT = 10, MILLI_PER_UNIT = 1000, CENT_TAIL = 3 };

static core_str_t bounded(const char *text, size_t capacity) {
    size_t length = 0;
    while (length < capacity && text[length] != 0) length++;
    return (core_str_t){.ptr = text, .len = length};
}

static void add_cents(core_buf_t *buffer, int64_t cents) {
    char place[NUMBER_BYTES];
    size_t length = words_cents_text(cents, place, sizeof place);
    core_buf_put_str(buffer, (core_str_t){.ptr = place, .len = length});
}

static void add_quantity(core_buf_t *buffer, int64_t quantity_milli) {
    char place[NUMBER_BYTES];
    size_t length = words_cents_text(quantity_milli / MILLI_PER_CENT, place, sizeof place);
    if (quantity_milli % MILLI_PER_UNIT == 0 && length > CENT_TAIL) length -= CENT_TAIL;
    core_buf_put_str(buffer, (core_str_t){.ptr = place, .len = length});
}

static void put_line(rows *builder, core_str_t name, core_str_t count) {
    rows_begin(builder, MIX_ATTEND_SHEET_LINE);
    rows_text_data(builder, MIX_ATTEND_SHEET_KEY_NAME, name);
    rows_text_data(builder, MIX_ATTEND_SHEET_KEY_COUNT_WORDS, count);
}

static void add_item_name(core_buf_t *buffer, const mix_sales_item *item) {
    if (item == NULL) {
        core_buf_put_str(buffer, core_str_from_cstr("unknown product"));
    } else if (item->name[0] != 0) {
        core_buf_put_str(buffer, bounded(item->name, sizeof item->name));
    } else {
        core_buf_put_str(buffer, core_str_from_cstr("inventory "));
        core_buf_put_str(buffer, bounded(item->inventory, sizeof item->inventory));
    }
}

static void put_ticket(rows *builder, core_str_t name, int64_t quantity_milli, int64_t cents) {
    char place[NAME_BYTES];
    core_buf_t buffer;
    if (!core_buf_init(&buffer, place, sizeof place)) return;
    add_quantity(&buffer, quantity_milli);
    core_buf_put_str(&buffer, core_str_from_cstr(" sold"));
    put_line(builder, name, core_buf_str(&buffer));
    rows_cents_data(builder, MIX_ATTEND_SHEET_KEY_AMOUNT, cents);
}

static void put_priced(rows *builder, const mix_sales_book *book, const mix_attend_price *price) {
    char place[NAME_BYTES];
    core_buf_t buffer;
    if (!core_buf_init(&buffer, place, sizeof place)) return;
    add_item_name(&buffer, mix_sales_item_at(book, price->item));
    core_buf_put_char(&buffer, ' ');
    add_cents(&buffer, price->unit_cents);
    core_buf_put_str(&buffer, core_str_from_cstr(" \xe2\x82\xac"));
    put_ticket(builder, core_buf_str(&buffer), price->quantity_milli, price->cents);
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

typedef struct ticket_sum {
    int64_t cents;
    int64_t milli;
} ticket_sum;

static void add_ticket(ticket_sum *sum, const mix_attend_price *price) {
    sum->cents = mix_attend_sheet_more(sum->cents, price->cents);
    sum->milli = mix_attend_sheet_more(sum->milli, price->quantity_milli);
}

static bool put_tickets(rows *builder, const mix_attend_door_read *read) {
    const mix_attend_door_scratch *scratch = read->scratch;
    ticket_sum others = {scratch->sums.rest_cents, scratch->sums.rest_milli};
    bool rest = scratch->sums.rest_lines > 0u;
    uint32_t shown = 0;
    for (uint32_t index = 0; index < scratch->price_count; index++) {
        const mix_attend_price *price = &scratch->prices[index];
        if (price->cents == 0 && price->quantity_milli == 0) continue;
        if (shown < MIX_ATTEND_SHEET_TICKETS) {
            put_priced(builder, read->book, price);
            shown++;
            continue;
        }
        rest = true;
        add_ticket(&others, price);
    }
    if (rest) put_ticket(builder, core_str_from_cstr("Other tickets"), others.milli, others.cents);
    return rest || shown > 0u;
}

static void put_gap(rows *builder, const char *name, int64_t cents) {
    if (cents == 0) return;
    put_line(builder, core_str_from_cstr(name), (core_str_t){0});
    rows_cents_data(builder, MIX_ATTEND_SHEET_KEY_AMOUNT, cents);
}

static void put_gaps(rows *builder, const mix_attend_door_read *read) {
    const mix_attend_door_sums *sums = &read->scratch->sums;
    int64_t remainder = mix_attend_sheet_less(read->door_cents, sums->income_cents);
    put_gap(builder, "Not from tickets", sums->other_lines_cents);
    put_gap(builder, "Discounts", mix_attend_sheet_less(0, sums->discount_cents));
    put_gap(builder, "Receipts above their lines", sums->above_cents);
    put_gap(builder, remainder < 0 ? "More sold than Money has" : "Not broken down", remainder);
}

static void put_note(rows *builder, core_str_t text) {
    rows_begin(builder, MIX_ATTEND_SHEET_NOTE);
    rows_text_data(builder, MIX_ATTEND_SHEET_KEY_TEXT, text);
}

static void put_count(rows *builder, const char *name, int64_t low_milli, int64_t high_milli) {
    char place[NAME_BYTES];
    core_buf_t buffer;
    if (!core_buf_init(&buffer, place, sizeof place)) return;
    add_quantity(&buffer, low_milli);
    if (low_milli != high_milli) {
        core_buf_put_str(&buffer, core_str_from_cstr(" to "));
        add_quantity(&buffer, high_milli);
    }
    rows_begin(builder, MIX_ATTEND_SHEET_COUNT);
    rows_text_data(builder, MIX_ATTEND_SHEET_KEY_NAME, core_str_from_cstr(name));
    rows_text_data(builder, MIX_ATTEND_SHEET_KEY_COUNT_WORDS, core_buf_str(&buffer));
}

static bool counts_known(const mix_attend_door_sums *sums) {
    return sums->receipts_with_lines > 0u || sums->entry_lines > 0u;
}

static bool no_free_entry_known(const mix_attend_door_sums *sums) {
    return sums->visitors.comps_most_milli == 0 && (sums->lines_gone > 0u || sums->paid_only > 0u);
}

static void put_counts(rows *builder, const mix_attend_door_sums *sums) {
    const mix_attend_sums *visitors = &sums->visitors;
    if (!counts_known(sums)) return;
    if (!no_free_entry_known(sums)) put_count(builder, "Free entries", visitors->comps_milli, visitors->comps_most_milli);
    put_count(builder, "Visitors", visitors->paid_milli + visitors->comps_milli,
              visitors->paid_most_milli + visitors->comps_most_milli);
}

static void put_scheme_note(rows *builder, const mix_scheme_pick *pick) {
    if (pick->entry != NULL) return;
    if (pick->source == MIX_SCHEME_TWO_SERIES) {
        put_note(builder, core_str_from_cstr("Two events with their own price schemes: each ticket counts as 1 visitor until this night has a scheme."));
        return;
    }
    put_note(builder, core_str_from_cstr("No price scheme is set, so each ticket counts as one visitor."));
}

typedef struct sold_elsewhere {
    const char *where;
    const char *counted_under;
    int64_t milli;
    int64_t cents;
} sold_elsewhere;

static void put_sold_note(rows *builder, const sold_elsewhere *sold) {
    char place[SENTENCE_BYTES];
    core_buf_t buffer;
    if ((sold->cents == 0 && sold->milli == 0) || !core_buf_init(&buffer, place, sizeof place)) return;
    core_buf_put_str(&buffer, core_str_from_cstr(sold->where));
    add_quantity(&buffer, sold->milli);
    core_buf_put_str(&buffer, core_str_from_cstr(", "));
    add_cents(&buffer, sold->cents);
    core_buf_put_str(&buffer, core_str_from_cstr(sold->counted_under));
    put_note(builder, core_buf_str(&buffer));
}

static void put_missing_note(rows *builder, const mix_attend_door_sums *sums) {
    uint64_t missing = (uint64_t)sums->lines_gone + sums->paid_only;
    char place[SENTENCE_BYTES];
    core_buf_t buffer;
    if (missing == 0u || !core_buf_init(&buffer, place, sizeof place)) return;
    core_buf_put_u64(&buffer, missing);
    core_buf_put_str(&buffer, core_str_from_cstr(missing == 1u ? " receipt has" : " receipts have"));
    core_buf_put_str(&buffer, core_str_from_cstr(" no lines, so the visitors can be more."));
    put_note(builder, core_buf_str(&buffer));
}

static void put_notes(rows *builder, const mix_attend_door_read *read) {
    const mix_attend_door_scratch *scratch = read->scratch;
    if (scratch->sums.receipts_with_lines == 0u && read->door_cents != 0) {
        put_note(builder, core_str_from_cstr("What was sold is not known for this night."));
    }
    if (counts_known(&scratch->sums)) put_scheme_note(builder, &scratch->pick);
    put_missing_note(builder, &scratch->sums);
    put_sold_note(builder, &(sold_elsewhere){.where = "Entry tickets sold at the bar: ",
                                             .counted_under = " \xe2\x82\xac. The money is counted under Bar.",
                                             .milli = scratch->sums.bar_milli, .cents = scratch->sums.bar_cents});
    put_sold_note(builder, &(sold_elsewhere){.where = "Entry tickets sold at another till: ",
                                             .counted_under = " \xe2\x82\xac. The money is counted under Other tills.",
                                             .milli = scratch->sums.till_milli, .cents = scratch->sums.till_cents});
}

static void put_door(rows *builder, const mix_attend_door_read *read) {
    if (read->open) put_note(builder, core_str_from_cstr("So far"));
    bool tickets = put_tickets(builder, read);
    put_gaps(builder, read);
    put_counts(builder, &read->scratch->sums);
    if (tickets || read->door_cents != 0) {
        rows_begin(builder, MIX_ATTEND_SHEET_TOTAL);
        rows_text_data(builder, MIX_ATTEND_SHEET_KEY_NAME, core_str_from_cstr("Together"));
        rows_cents_data(builder, MIX_ATTEND_SHEET_KEY_AMOUNT, read->door_cents);
    }
    if (!tickets && read->door_cents == 0) put_note(builder, core_str_from_cstr("No tickets were sold."));
    put_notes(builder, read);
}

static bool no_door_said(const mix_attend_door_read *read) {
    const mix_attend_door_sums *sums = &read->scratch->sums;
    return read->door_cents == 0 && sums->night_receipts > 0u && sums->lines_gone == 0u && sums->paid_only == 0u;
}

static void fill_door(rows *builder, const void *subject) {
    const mix_attend_door_read *read = subject;
    char date[WORDS_DATE_BYTES + 1];
    char day[WORDS_DAY_BYTES];
    size_t length = words_date_text(read->night, date, sizeof date);
    rows_begin(builder, MIX_ATTEND_SHEET_NIGHT);
    rows_text_data(builder, MIX_ATTEND_SHEET_KEY_ID, (core_str_t){.ptr = date, .len = length});
    rows_text_data(builder, MIX_ATTEND_SHEET_KEY_DAY, (core_str_t){.ptr = day, .len = words_day_text(read->night, day, sizeof day)});
    if (!read->money_unknown && (counts_known(&read->scratch->sums) || no_door_said(read))) {
        put_door(builder, read);
        return;
    }
    put_note(builder, core_str_from_cstr("What was sold is not known for this night."));
}

static bool asked_well(const mix_attend_door_read *read) {
    if (read == NULL || read->book == NULL || read->entries == NULL) return false;
    if (read->schemes == NULL || read->scratch == NULL) return false;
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
