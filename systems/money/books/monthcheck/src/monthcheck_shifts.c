#include <stdint.h>
#include <string.h>

#include "lib/fmt/eutime/eutime.h"
#include "systems/money/books/monthcheck/src/monthcheck_inner.h"

enum { MONTHCHECK_EVENT_CANCELLED = 3 };

static bool night_has_receipts(const money_sales_shared_sales *sales, int32_t night) {
    const money_sales_shared_night *record = money_sales_shared_night_of(sales, night);
    return record != NULL && (record->receipts != 0 || record->bar_cents != 0 || record->door_cents != 0);
}

static bool calendar_has_live_event(const money_venue_venue *venue, int32_t night) {
    for (size_t index = 0; index < MONEY_VENUE_EVENTS_CAP; index++) {
        const money_venue_event *known = money_venue_event_at(venue, index);
        if (known == NULL || money_venue_event_night(known) != night) continue;
        if (known->core.status != MONTHCHECK_EVENT_CANCELLED) return true;
    }
    return false;
}

static bool left_has_event(const money_venue_venue *venue, int32_t night) {
    money_venue_span span = {.from_utc = eutime_night_start_utc(night, MONTHCHECK_UTC_OFFSET_S),
                             .to_utc = eutime_night_start_utc(night + 1, MONTHCHECK_UTC_OFFSET_S)};
    money_venue_shifts_event event;
    uint32_t place = 0;
    while (money_venue_shifts_left_next(venue, &span, &place, &event)) {
        if (eutime_night(event.start_utc, MONTHCHECK_UTC_OFFSET_S) == night) return true;
    }
    return false;
}

static bool till_only_without_event(const monthcheck_scope *scope, int32_t night) {
    if (!money_till_day_is_till(scope->inputs->till_days, night)) return false;
    return !calendar_has_live_event(scope->inputs->venue, night) && !left_has_event(scope->inputs->venue, night);
}

static void note_unstaffed(const monthcheck_scope *scope, int32_t night, monthcheck_staffing *result) {
    bool staffed = (result->staffed_nights >> (night - scope->month) & 1) != 0;
    if (staffed || !night_has_receipts(scope->inputs->sales, night)) return;
    if (till_only_without_event(scope, night)) return;
    if (result->unstaffed_night == 0) result->unstaffed_day = night;
    result->unstaffed_night++;
}

bool monthcheck_staffing_of(const monthcheck_scope *scope, monthcheck_staffing *result) {
    memset(result, 0, sizeof *result);
    if (scope->inputs->venue == NULL || scope->inputs->sales == NULL) return false;
    monthcheck_staff_month(scope, result);
    for (int32_t night = scope->month; night <= scope->last_day; night++) note_unstaffed(scope, night, result);
    return true;
}

static bool unmirrored_device(const monthcheck_scope *scope, uint8_t *device) {
    for (uint8_t number = 1;; number++) {
        const books_fiscal_device_set *record = fiscal_device(scope->inputs->fiscal, number);
        if (record == NULL) return false;
        if (record->mirror != BOOKS_MIRROR_NONE || !fiscal_active(scope->inputs->fiscal, number, scope->month)) continue;
        *device = number;
        return true;
    }
}

static void staffing_gap(const monthcheck_scope *scope, const monthcheck_staffing *staffing, monthcheck_item *item) {
    uint8_t device = 0;
    if (staffing->unstaffed_night != 0) {
        monthcheck_open(item, MONTHCHECK_CODE_NIGHT_UNSTAFFED, 0);
        item->day = staffing->unstaffed_day;
        item->count = staffing->unstaffed_night;
    } else if (staffing->unfixed != 0) {
        monthcheck_open(item, MONTHCHECK_CODE_TIMES_NOT_FIXED, 0);
        item->day = staffing->unfixed_day;
        item->count = staffing->unfixed;
    } else if (staffing->staffed == 0) {
        monthcheck_not_set_up(scope, MONTHCHECK_CODE_NO_SHIFT, item);
    } else if (unmirrored_device(scope, &device)) {
        monthcheck_open(item, MONTHCHECK_CODE_UNSEEN_NIGHTS, device);
    }
}

bool monthcheck_item_shifts(const monthcheck_scope *scope, monthcheck_item *item) {
    monthcheck_staffing staffing;
    if (scope->inputs->fiscal == NULL || scope->inputs->months == NULL || scope->inputs->till_days == NULL ||
        !monthcheck_staffing_of(scope, &staffing)) {
        return false;
    }
    staffing_gap(scope, &staffing, item);
    monthcheck_settle(scope, BOOKS_ITEM_SHIFTS, false, item);
    return true;
}
