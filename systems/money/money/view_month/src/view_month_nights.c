#include <stdint.h>
#include <string.h>

#include "lib/base/core/buf.h"
#include "lib/view/words/words.h"
#include "systems/money/money/view_month/src/view_month_part.h"

enum { VIEW_MONTH_EVENT_CANCELLED = 3, VIEW_MONTH_NAME_BYTES = MONEY_VENUE_TEXT + 3 };
enum { VIEW_MONTH_UTF8_MASK = 0xC0, VIEW_MONTH_UTF8_NEXT = 0x80 };

typedef struct view_month_earlier {
    int64_t income;
    int64_t cost;
    uint32_t count;
    uint32_t incomplete;
    uint32_t not_final;
    bool estimated;
    bool with_vat;
    bool overflow;
} view_month_earlier;

static bool view_month_event_before(const money_venue_event *candidate, const money_venue_event *held) {
    int order = 0;
    if (candidate->core.start_utc != held->core.start_utc) return candidate->core.start_utc < held->core.start_utc;
    order = memcmp(candidate->core.event_id, held->core.event_id, MONEY_VENUE_ID_BYTES);
    return order < 0;
}

static void view_month_take_event(const money_venue_event *event, const money_venue_event **first,
                                  const money_venue_event **second) {
    if (*first == NULL || view_month_event_before(event, *first)) {
        *second = *first;
        *first = event;
        return;
    }
    if (*second == NULL || view_month_event_before(event, *second)) *second = event;
}

static bool view_month_event_shown(const money_venue_event *event, int32_t day) {
    if (event == NULL || event->core.brand == 0 || event->core.status == VIEW_MONTH_EVENT_CANCELLED) return false;
    return money_venue_event_night(event) == day;
}

static uint32_t view_month_day_events(const view_month_sheet_read *read, int32_t day,
                                      const money_venue_event **first, const money_venue_event **second) {
    uint32_t count = 0;
    size_t index = 0;
    *first = NULL;
    *second = NULL;
    while (index < MONEY_VENUE_EVENTS_CAP) {
        const money_venue_event *event = money_venue_event_at(read->venue, index);
        if (view_month_event_shown(event, day)) {
            count++;
            view_month_take_event(event, first, second);
        }
        index++;
    }
    return count;
}

static size_t view_month_cut_length(const char *name) {
    size_t length = MONEY_VENUE_TEXT;
    while (length > 0 && name[length - 1u] != ' ') length--;
    while (length > 0 && name[length - 1u] == ' ') length--;
    if (length > 0) return length;
    length = MONEY_VENUE_TEXT - 1u;
    while (length > 0 && ((unsigned char)name[length] & VIEW_MONTH_UTF8_MASK) == VIEW_MONTH_UTF8_NEXT) length--;
    return length;
}

static void view_month_put_event_name(rows *builder, uint8_t key, const money_venue_event *event) {
    char shown[VIEW_MONTH_NAME_BYTES];
    core_buf_t out;
    size_t length = 0;
    if (event == NULL || !core_buf_init(&out, shown, sizeof shown)) return;
    while (length < MONEY_VENUE_TEXT && event->name[length] != '\0') length++;
    if (length == 0) return;
    core_buf_put(&out, event->name, length < MONEY_VENUE_TEXT ? length : view_month_cut_length(event->name));
    if (length == MONEY_VENUE_TEXT) core_buf_put_str(&out, core_str_from_cstr("\xE2\x80\xA6"));
    rows_text(builder, key, core_buf_str(&out));
}

static void view_month_put_events(rows *builder, const view_month_sheet_read *read, const costs_month_night *night) {
    const money_venue_event *first = NULL;
    const money_venue_event *second = NULL;
    if (!night->took_place) return;
    uint32_t count = view_month_day_events(read, night->day, &first, &second);
    rows_unsigned(builder, VIEW_MONTH_KEY_EVENTS, count);
    view_month_put_event_name(builder, VIEW_MONTH_KEY_EVENT, first);
    view_month_put_event_name(builder, VIEW_MONTH_KEY_SECOND_EVENT, second);
}

static bool view_month_till_empty(const costs_month_night *night) {
    return night->only_till && night->missing == 0 && night->cost_cents == 0;
}

static const char *view_month_night_costs(const costs_month_night *night, bool reckoned) {
    if (!reckoned) return "away";
    if (view_month_till_empty(night)) return "till";
    if (!night->left_known) return night->missing > 0 && night->cost_cents != 0 ? "part" : "open";
    if (night->estimated) return "about";
    return night->cost_cents == 0 ? "none" : "known";
}

static void view_month_put_night(rows *builder, const view_month_sheet_read *read, const costs_month_night *night) {
    char date[WORDS_DATE_BYTES];
    size_t length = words_date_text(night->day, date, sizeof date);
    bool show_cost = read->month->has_lines && !view_month_till_empty(night);
    rows_begin(builder, VIEW_MONTH_SHAPE_NIGHT);
    rows_text(builder, VIEW_MONTH_KEY_ID, (core_str_t){date, length});
    view_month_put_link(builder, "night:", date, length);
    rows_signed(builder, VIEW_MONTH_KEY_NIGHT_DAY, night->day);
    view_month_put_events(builder, read, night);
    view_month_put_known(builder, VIEW_MONTH_KEY_GROSS, night->income_state != COSTS_NIGHT_SALES_ABSENT, night->gross_cents);
    view_month_put_known(builder, VIEW_MONTH_KEY_NET, night->income_state == COSTS_NIGHT_SALES_KNOWN, night->net_cents);
    view_month_put_switch(builder, VIEW_MONTH_KEY_FINAL, night->final);
    view_month_put_known(builder, VIEW_MONTH_KEY_COST, show_cost, night->cost_cents);
    view_month_put_words(builder, VIEW_MONTH_KEY_COSTS, view_month_night_costs(night, read->month->has_lines));
    view_month_put_switch(builder, VIEW_MONTH_KEY_ONLY_TILL, night->only_till);
}

static int64_t view_month_night_income(const costs_month_night *night) {
    if (night->income_state == COSTS_NIGHT_SALES_ABSENT) return 0;
    return night->income_state == COSTS_NIGHT_SALES_KNOWN ? night->net_cents : night->gross_cents;
}

static void view_month_add_night(view_month_earlier *earlier, const costs_month_night *night, bool costs) {
    if (night->took_place) earlier->count++;
    if (__builtin_add_overflow(earlier->income, view_month_night_income(night), &earlier->income)) earlier->overflow = true;
    if (__builtin_add_overflow(earlier->cost, night->cost_cents, &earlier->cost)) earlier->overflow = true;
    earlier->estimated = earlier->estimated || night->estimated;
    earlier->with_vat = earlier->with_vat || night->income_state == COSTS_NIGHT_SALES_NO_VAT;
    if (costs ? !night->left_known : night->income_state == COSTS_NIGHT_SALES_ABSENT) earlier->incomplete++;
    if (!night->final) earlier->not_final++;
}

static void view_month_put_earlier(rows *builder, const costs_month *month, uint32_t from, uint32_t count) {
    static const char all[] = "all";
    view_month_earlier earlier = {0};
    bool costs = month->has_lines;
    for (uint32_t index = from; index < count; index++) view_month_add_night(&earlier, &month->night[index], costs);
    rows_begin(builder, VIEW_MONTH_SHAPE_EARLIER);
    view_month_put_words(builder, VIEW_MONTH_KEY_ID, "earlier");
    view_month_put_link(builder, "page_nights:", all, sizeof all - 1);
    rows_unsigned(builder, VIEW_MONTH_KEY_NIGHTS, earlier.count);
    view_month_put_known(builder, VIEW_MONTH_KEY_INCOME, !earlier.overflow, earlier.income);
    view_month_put_known(builder, VIEW_MONTH_KEY_COST, costs && !earlier.overflow, earlier.cost);
    view_month_put_switch(builder, VIEW_MONTH_KEY_WITH_VAT, earlier.with_vat);
    view_month_put_switch(builder, VIEW_MONTH_KEY_ESTIMATED, costs && earlier.estimated);
    rows_unsigned(builder, VIEW_MONTH_KEY_INCOMPLETE, earlier.incomplete);
    rows_unsigned(builder, VIEW_MONTH_KEY_OPEN, earlier.not_final);
}

void view_month_fill_nights(rows *builder, const view_month_sheet_read *read) {
    uint32_t count = view_month_nights(read->month);
    uint32_t single = count > VIEW_MONTH_NIGHTS_SINGLE ? VIEW_MONTH_NIGHTS_SINGLE - 1u : count;
    for (uint32_t index = 0; index < single; index++) view_month_put_night(builder, read, &read->month->night[index]);
    if (single < count) view_month_put_earlier(builder, read->month, single, count);
}
