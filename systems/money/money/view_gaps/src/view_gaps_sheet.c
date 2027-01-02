#include <stdint.h>
#include <string.h>

#include "lib/base/core/narrow.h"
#include "lib/view/words/words.h"
#include "systems/money/money/view_gaps/src/view_gaps_part.h"

enum { VIEW_GAPS_SHORTEST_MONTH = 28 };

static uint32_t view_gaps_month_mask(const costs_gap *gap) {
    return gap->kind == COSTS_GAP_BILL ? 0u : (gap->nights & ((UINT32_C(1) << VIEW_GAPS_MONTH_BITS) - 1u));
}

static bool view_gaps_night_in_mask(uint32_t mask, int32_t day, int32_t first) {
    int64_t offset = (int64_t)day - (int64_t)first;
    uint32_t bit = 0u;
    if (offset < 0 || offset >= VIEW_GAPS_MONTH_BITS) return false;
    if (!core_narrow_u32((uint64_t)offset, &bit)) return false;
    return ((mask >> bit) & 1u) != 0u;
}

static bool view_gaps_same_days(const costs_month *month, int32_t first, uint32_t mask, const view_gaps_span *span) {
    uint32_t nights = month->n_nights < COSTS_MONTH_NIGHTS_CAP ? month->n_nights : COSTS_MONTH_NIGHTS_CAP;
    if (span->count <= 1u) return span->count == 1u;
    for (uint32_t index = 0; index < nights; index++) {
        const costs_month_night *night = &month->night[index];
        if (!night->took_place || night->day <= span->first_day || night->day >= span->last_day) continue;
        if (!view_gaps_night_in_mask(mask, night->day, first)) return false;
    }
    return true;
}

view_gaps_span view_gaps_measure(const view_gaps_sheet_read *read, const costs_gap *gap) {
    view_gaps_span span = {0};
    uint32_t mask = view_gaps_month_mask(gap);
    for (uint32_t bit = 0; bit < VIEW_GAPS_MONTH_BITS; bit++) {
        if (((mask >> bit) & 1u) == 0u) continue;
        int32_t day = read->first + (int32_t)bit;
        if (span.count == 0u) span.first_day = day;
        span.last_day = day;
        span.count++;
    }
    span.same_days = view_gaps_same_days(read->month, read->first, mask, &span);
    return span;
}

uint32_t view_gaps_count(const costs_gaps *gaps) {
    return gaps->count < COSTS_GAPS_MAX ? gaps->count : COSTS_GAPS_MAX;
}

static uint32_t view_gaps_total(const costs_gaps *gaps) {
    uint32_t count = view_gaps_count(gaps);
    if (gaps->left_out > UINT32_MAX - count) return UINT32_MAX;
    return count + gaps->left_out;
}

core_str_t view_gaps_key(const costs_gap *gap) {
    size_t length = 0;
    while (length < COSTS_GAP_KEY_BYTES && gap->key[length] != '\0') length++;
    return (core_str_t){gap->key, length};
}

uint32_t view_gaps_sheet_before(const costs_gaps *gaps, core_str_t after) {
    if (gaps == NULL || after.len == 0 || after.ptr == NULL) return 0;
    uint32_t count = view_gaps_count(gaps);
    for (uint32_t index = 0; index < count; index++) {
        if (core_str_eq(view_gaps_key(&gaps->gap[index]), after)) return index + 1u < count ? index + 1u : 0;
    }
    return 0;
}

bool view_gaps_sheet_has(const costs_gaps *gaps, uint32_t part) {
    if (gaps == NULL) return false;
    if (part == VIEW_GAPS_PART_QUESTIONS || part == VIEW_GAPS_PART_SUM) return view_gaps_count(gaps) > 0;
    return false;
}

static const char *view_gaps_kind_word(uint8_t kind) {
    if (kind == COSTS_GAP_CREW) return "crew";
    if (kind == COSTS_GAP_NIGHT) return "night";
    return kind == COSTS_GAP_BILL ? "bill" : "line";
}

static const char *view_gaps_unit_word(uint8_t unit) {
    if (unit == VIEW_GAPS_UNIT_HOURS) return "hours";
    return unit == VIEW_GAPS_UNIT_PEOPLE ? "people" : "none";
}

static uint32_t view_gaps_line_limit(const costs_book *book) {
    return book->n_lines < COSTS_LINES_CAP ? book->n_lines : COSTS_LINES_CAP;
}

static const char *view_gaps_night_slot_unit(const costs_fit_ask *ask) {
    uint8_t how;
    if (ask->line == 0u || ask->line > view_gaps_line_limit(ask->book)) return "money";
    how = ask->book->line[ask->line - 1u].how;
    if (!costs_gaps_priced(ask)) return "money";
    if (how == MONEY_COSTS_PER_HOUR) return "hours";
    if (how == MONEY_COSTS_PER_PERSON_NIGHT || how == MONEY_COSTS_PER_PERSON_EVENT) return "people";
    return "money";
}

static const char *view_gaps_slot_unit(const costs_book *book, const costs_gap *gap, uint32_t slot, uint8_t unit) {
    uint32_t line;
    if (gap->kind == COSTS_GAP_CREW) {
        line = gap->line[slot];
        if (line > 0u && line <= view_gaps_line_limit(book) && book->line[line - 1u].how == MONEY_COSTS_PER_HOUR) {
            return "hours";
        }
        return "people";
    }
    if (gap->kind == COSTS_GAP_BILL || unit == VIEW_GAPS_UNIT_NONE) return "money";
    return unit == VIEW_GAPS_UNIT_HOURS ? "hours" : "people";
}

static int32_t view_gaps_month_last(int32_t first) {
    int32_t next = first + VIEW_GAPS_SHORTEST_MONTH;
    while (next - first < COSTS_MONTH_NIGHTS_CAP && !costs_month_start(next)) next++;
    return next - 1;
}

static bool view_gaps_place_filled(const costs_book *book, uint32_t line, int32_t day, const uint8_t event[MONEY_COSTS_ID_BYTES]) {
    costs_place place = {.line = line, .day = day};
    uint32_t bill_fact = 0;
    memcpy(place.event, event, MONEY_COSTS_ID_BYTES);
    return costs_entered(book, &place) != NULL || costs_billed(book, &place, &bill_fact) != NULL;
}

__attribute__((noinline)) static bool view_gaps_day_vat_known(const view_gaps_sheet_read *read, int32_t month_last, uint32_t line, int32_t day) {
    costs_fit_ask ask = {.book = read->book, .venue = read->venue, .line = line, .day = day, .month_last = month_last};
    costs_night_cursor cursor = {.step = 0};
    costs_night_event met;
    bool checked = false;
    if (read->book->line[line - 1u].how != MONEY_COSTS_PER_PERSON_EVENT) return costs_gaps_vat_of(&ask, NULL, NULL);
    while (costs_night_next_event(read->venue, day, &cursor, &met)) {
        if (met.cancelled || view_gaps_place_filled(read->book, line, day, met.held.identity)) continue;
        ask.only_event = met.held.identity;
        checked = true;
        if (!costs_gaps_vat_of(&ask, NULL, NULL)) return false;
    }
    return checked ? true : costs_gaps_vat_of(&ask, NULL, NULL);
}

static bool view_gaps_slot_asks_vat(const view_gaps_sheet_read *read, const costs_gap *gap, uint32_t slot, int32_t month_last) {
    if (gap->kind != COSTS_GAP_CREW && gap->kind != COSTS_GAP_NIGHT) return !gap->vat_known;
    uint32_t line = gap->line[slot];
    if (line == 0u || line > view_gaps_line_limit(read->book)) return true;
    for (uint32_t offset = 0u; offset < VIEW_GAPS_MONTH_BITS; offset++) {
        if (((gap->nights >> offset) & 1u) == 0u) continue;
        if (!view_gaps_day_vat_known(read, month_last, line, read->first + (int32_t)offset)) return true;
    }
    return false;
}

static int32_t view_gaps_first_mask_day(int32_t first, uint32_t nights) {
    for (uint32_t offset = 0u; offset < VIEW_GAPS_MONTH_BITS; offset++) {
        if (((nights >> offset) & 1u) != 0u) return first + (int32_t)offset;
    }
    return first;
}

static void view_gaps_put_fields(rows *builder, const view_gaps_sheet_read *read, const costs_gap *gap, uint8_t unit) {
    bool multi = gap->kind == COSTS_GAP_CREW || gap->kind == COSTS_GAP_NIGHT;
    uint32_t count = multi ? gap->n_lines : 1u;
    int32_t month_last = view_gaps_month_last(read->first);
    int32_t day = view_gaps_first_mask_day(read->first, gap->nights);
    if (count > COSTS_GAP_LINES_MAX) count = COSTS_GAP_LINES_MAX;
    for (uint32_t slot = 0; slot < count; slot++) {
        costs_fit_ask ask = {.book = read->book, .venue = read->venue, .line = gap->line[slot],
                             .day = day, .month_last = month_last};
        const char *unit_word = gap->kind == COSTS_GAP_NIGHT ? view_gaps_night_slot_unit(&ask)
                                                             : view_gaps_slot_unit(read->book, gap, slot, unit);
        rows_begin(builder, VIEW_GAPS_SHAPE_FIELDS);
        rows_unsigned(builder, VIEW_GAPS_KEY_ID, gap->kind == COSTS_GAP_NIGHT ? gap->line[slot] : slot + 1u);
        view_gaps_put_line_name(builder, read->book, VIEW_GAPS_KEY_LABEL, gap->line[slot]);
        view_gaps_put_words(builder, VIEW_GAPS_KEY_FIELD_UNIT, unit_word);
        view_gaps_put_switch(builder, VIEW_GAPS_KEY_ASKS_VAT, view_gaps_slot_asks_vat(read, gap, slot, month_last));
        if (gap->kind == COSTS_GAP_NIGHT) view_gaps_put_night_start(builder, &ask, unit_word);
    }
}

static void view_gaps_put_income(rows *builder, const view_gaps_sheet_read *read, const costs_gap *gap, const view_gaps_span *span) {
    uint32_t nights = read->month->n_nights < COSTS_MONTH_NIGHTS_CAP ? read->month->n_nights : COSTS_MONTH_NIGHTS_CAP;
    if (gap->kind != COSTS_GAP_NIGHT || span->count == 0u) return;
    for (uint32_t index = 0u; index < nights; index++) {
        const costs_month_night *night = &read->month->night[index];
        if (night->day != span->first_day) continue;
        if (night->income_state != COSTS_NIGHT_SALES_ABSENT) view_gaps_put_cents(builder, VIEW_GAPS_KEY_INCOME, night->gross_cents);
        return;
    }
}

static void view_gaps_put_amounts(rows *builder, const costs_gap *gap, uint8_t unit) {
    int64_t together = 0;
    if (gap->suggested || (gap->kind == COSTS_GAP_BILL && gap->each_cents != 0)) view_gaps_put_cents(builder, VIEW_GAPS_KEY_EACH_CENTS, gap->each_cents);
    if (!gap->suggested) return;
    if (unit != VIEW_GAPS_UNIT_NONE) view_gaps_put_hundredths(builder, VIEW_GAPS_KEY_EACH_HUNDREDTHS, gap->each_number);
    if (gap->entries > 0u && !__builtin_mul_overflow(gap->each_cents, (int64_t)gap->entries, &together)) {
        view_gaps_put_cents(builder, VIEW_GAPS_KEY_TOGETHER_CENTS, together);
    }
    if (gap->since_day > 0 && gap->since_day <= WORDS_LAST_DAY) rows_signed(builder, VIEW_GAPS_KEY_SINCE_DAY, gap->since_day);
}

static void view_gaps_put_days(rows *builder, const view_gaps_span *span) {
    rows_unsigned(builder, VIEW_GAPS_KEY_NIGHTS, span->count);
    if (span->count > 0) rows_signed(builder, VIEW_GAPS_KEY_FIRST_DAY, span->first_day);
    if (span->count > 0) rows_signed(builder, VIEW_GAPS_KEY_LAST_DAY, span->last_day);
    view_gaps_put_switch(builder, VIEW_GAPS_KEY_SAME_DAYS, span->same_days);
}

static bool view_gaps_is_event_line(const costs_book *book, uint32_t line) {
    return line > 0u && line <= view_gaps_line_limit(book) && book->line[line - 1u].how == MONEY_COSTS_PER_PERSON_EVENT;
}

static const char *view_gaps_per_word(const costs_book *book, const costs_gap *gap) {
    uint32_t count = gap->n_lines < COSTS_GAP_LINES_MAX ? gap->n_lines : COSTS_GAP_LINES_MAX;
    if (gap->kind == COSTS_GAP_BILL) return NULL;
    if (count == 0u) return "night";
    for (uint32_t slot = 0u; slot < count; slot++) {
        if (!view_gaps_is_event_line(book, gap->line[slot])) return "night";
    }
    return "event";
}

static void view_gaps_put_links(rows *builder, const view_gaps_sheet_read *read, uint32_t index, uint32_t count) {
    bool last = index + 1u == view_gaps_count(read->gaps) && count > 1u;
    view_gaps_put_month_link(builder, VIEW_GAPS_KEY_TO_MONTH, read->first, "money_month:");
    if (last) view_gaps_put_month_link(builder, VIEW_GAPS_KEY_TO_GAPS, read->first, "money_gaps:");
}

static void view_gaps_put_per(rows *builder, const view_gaps_sheet_read *read, const costs_gap *gap, const view_gaps_span *span) {
    const char *per = view_gaps_per_word(read->book, gap);
    if (per != NULL) {
        view_gaps_put_words(builder, VIEW_GAPS_KEY_PER, per);
        rows_unsigned(builder, VIEW_GAPS_KEY_ENTRIES, gap->entries);
    }
    view_gaps_put_income(builder, read, gap, span);
}

static void view_gaps_put_question(rows *builder, const view_gaps_sheet_read *read, uint32_t index, uint32_t count) {
    const costs_gap *gap = &read->gaps->gap[index];
    view_gaps_span span = view_gaps_measure(read, gap);
    uint8_t unit = view_gaps_unit_of(read->book, gap);
    rows_begin(builder, VIEW_GAPS_SHAPE_ROOT);
    rows_text(builder, VIEW_GAPS_KEY_ID, view_gaps_key(gap));
    view_gaps_put_words(builder, VIEW_GAPS_KEY_KIND, view_gaps_kind_word(gap->kind));
    view_gaps_put_name(builder, read, gap, &span);
    view_gaps_put_days(builder, &span);
    view_gaps_put_switch(builder, VIEW_GAPS_KEY_SUGGESTED, gap->suggested);
    view_gaps_put_words(builder, VIEW_GAPS_KEY_UNIT, view_gaps_unit_word(unit));
    view_gaps_put_amounts(builder, gap, unit);
    rows_signed(builder, VIEW_GAPS_KEY_MONTH_DAY, read->first);
    rows_unsigned(builder, VIEW_GAPS_KEY_PLACE, index + 1u);
    rows_unsigned(builder, VIEW_GAPS_KEY_OF_COUNT, count);
    view_gaps_put_links(builder, read, index, count);
    view_gaps_put_switch(builder, VIEW_GAPS_KEY_VAT_KNOWN, gap->vat_known);
    view_gaps_put_per(builder, read, gap, &span);
    view_gaps_put_fields(builder, read, gap, unit);
}

static void view_gaps_put_done(rows *builder, int32_t first) {
    rows_begin(builder, VIEW_GAPS_SHAPE_ROOT);
    view_gaps_put_words(builder, VIEW_GAPS_KEY_ID, "done");
    view_gaps_put_words(builder, VIEW_GAPS_KEY_KIND, "done");
    rows_unsigned(builder, VIEW_GAPS_KEY_NIGHTS, 0);
    view_gaps_put_switch(builder, VIEW_GAPS_KEY_SAME_DAYS, false);
    view_gaps_put_switch(builder, VIEW_GAPS_KEY_SUGGESTED, false);
    rows_signed(builder, VIEW_GAPS_KEY_MONTH_DAY, first);
    rows_unsigned(builder, VIEW_GAPS_KEY_PLACE, 0);
    rows_unsigned(builder, VIEW_GAPS_KEY_OF_COUNT, 0);
    view_gaps_put_month_link(builder, VIEW_GAPS_KEY_TO_MONTH, first, "money_month:");
    view_gaps_put_switch(builder, VIEW_GAPS_KEY_VAT_KNOWN, true);
}

static uint32_t view_gaps_open_count(const view_gaps_sheet_read *read) {
    return read->open == NULL ? 0u : read->open->count;
}

static uint32_t view_gaps_sum_total(const view_gaps_sheet_read *read) {
    uint32_t total = view_gaps_total(read->gaps);
    uint32_t open_count = view_gaps_open_count(read);
    if (open_count > UINT32_MAX - total) return UINT32_MAX;
    return total + open_count;
}

static void view_gaps_fill_questions(rows *builder, const view_gaps_sheet_read *read) {
    uint32_t count = view_gaps_count(read->gaps);
    uint32_t total = view_gaps_total(read->gaps);
    uint32_t start = view_gaps_sheet_before(read->gaps, read->after);
    uint32_t end = count;
    if (count == 0) {
        if (view_gaps_open_count(read) == 0u) view_gaps_put_done(builder, read->first);
        return;
    }
    if (read->limit > 0 && read->limit < count - start) end = start + read->limit;
    for (uint32_t index = start; index < end; index++) view_gaps_put_question(builder, read, index, total);
    if (end < count) rows_rest(builder, VIEW_GAPS_SHAPE_ROOT, count - end);
}

static uint32_t view_gaps_put_open_first(rows *builder, const view_gaps_sheet_read *read) {
    uint32_t open_count = view_gaps_open_count(read);
    uint32_t shown = open_count < VIEW_GAPS_FIRST_MAX ? open_count : VIEW_GAPS_FIRST_MAX;
    if (read->open == NULL) return 0u;
    for (uint32_t index = 0u; index < shown; index++) {
        rows_begin(builder, VIEW_GAPS_SHAPE_FIRST);
        view_gaps_put_words(builder, VIEW_GAPS_KEY_NAME, "No event");
        rows_unsigned(builder, VIEW_GAPS_KEY_NIGHTS, 1u);
        rows_signed(builder, VIEW_GAPS_KEY_FIRST_DAY, read->open->day[index]);
    }
    return shown;
}

static void view_gaps_put_gap_first(rows *builder, const view_gaps_sheet_read *read, uint32_t open_shown) {
    uint32_t count = view_gaps_count(read->gaps);
    uint32_t shown = count < VIEW_GAPS_FIRST_MAX - open_shown ? count : VIEW_GAPS_FIRST_MAX - open_shown;
    for (uint32_t index = 0u; index < shown; index++) {
        const costs_gap *gap = &read->gaps->gap[index];
        view_gaps_span span = view_gaps_measure(read, gap);
        rows_begin(builder, VIEW_GAPS_SHAPE_FIRST);
        view_gaps_put_name(builder, read, gap, &span);
        rows_unsigned(builder, VIEW_GAPS_KEY_NIGHTS, span.count);
        if (gap->kind == COSTS_GAP_NIGHT && span.count > 0u) rows_signed(builder, VIEW_GAPS_KEY_FIRST_DAY, span.first_day);
    }
}

static void view_gaps_fill_sum(rows *builder, const view_gaps_sheet_read *read) {
    uint32_t open_shown = 0u;
    if (view_gaps_count(read->gaps) == 0u && view_gaps_open_count(read) == 0u) return;
    rows_begin(builder, VIEW_GAPS_SHAPE_ROOT);
    view_gaps_put_words(builder, VIEW_GAPS_KEY_ID, "missing");
    rows_unsigned(builder, VIEW_GAPS_KEY_MISSING, view_gaps_sum_total(read));
    view_gaps_put_month_link(builder, VIEW_GAPS_KEY_TO_GAPS, read->first, "money_gaps:");
    open_shown = view_gaps_put_open_first(builder, read);
    view_gaps_put_gap_first(builder, read, open_shown);
}

static void view_gaps_fill(rows *builder, const void *subject) {
    const view_gaps_sheet_read *read = subject;
    if (read->part == VIEW_GAPS_PART_SUM) view_gaps_fill_sum(builder, read);
    else view_gaps_fill_questions(builder, read);
}

static bool view_gaps_pointers_present(const view_gaps_sheet_read *read) {
    return read != NULL && read->book != NULL && read->venue != NULL && read->month != NULL && read->gaps != NULL;
}

static bool view_gaps_read_valid(const view_gaps_sheet_read *read) {
    if (!view_gaps_pointers_present(read)) return false;
    if (read->first < VIEW_GAPS_SHEET_NIGHT_MIN || read->first > VIEW_GAPS_SHEET_NIGHT_MAX) return false;
    return read->part == VIEW_GAPS_PART_QUESTIONS || read->part == VIEW_GAPS_PART_SUM;
}

bool view_gaps_sheet_collect(const view_gaps_sheet_read *read, unsigned char *place, uint32_t capacity, uint32_t *bytes) {
    rows_reply reply = {.fill = view_gaps_fill, .subject = read};
    if (bytes != NULL) *bytes = 0;
    if (!view_gaps_read_valid(read) || place == NULL || bytes == NULL) return false;
    return rows_collect(&reply, place, capacity, bytes);
}
