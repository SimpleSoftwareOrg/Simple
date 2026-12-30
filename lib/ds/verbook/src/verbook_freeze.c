#include <stdbool.h>
#include <stdint.h>

#include "lib/ds/verbook/src/verbook_internal.h"
#include "lib/ds/verbook/verbook.h"
#include "lib/fmt/eutime/eutime.h"

enum { WRAP_WEEKS = 2 };

enum { DAY_S = 86400, MINUTE_S = 60, DAY_MINUTES = 1440, WEEK_DAYS = 7, WEEK_MINUTES = 10080 };
enum { FIRST_DAY = 10958, AFTER_LAST_DAY = 47481 };

static uint32_t at_most_a_day(uint32_t minute) {
    return minute < DAY_MINUTES ? minute : DAY_MINUTES;
}

static bool is_weekly(const verbook_weekly *quiet, uint32_t minute_of_week) {
    uint32_t from = at_most_a_day(quiet->from_minute);
    uint32_t until = at_most_a_day(quiet->until_minute);
    uint32_t length = until > from ? until - from : until + DAY_MINUTES - from;
    for (uint32_t day = 0; day < WEEK_DAYS; day++) {
        uint32_t since = (minute_of_week + WRAP_WEEKS * WEEK_MINUTES - day * DAY_MINUTES - from) % WEEK_MINUTES;
        if ((quiet->days >> day & 1u) != 0 && since < length) return true;
    }
    return false;
}

static bool is_between(const verbook_dates *quiet, int64_t minute) {
    int64_t from = INT64_C(1) * quiet->from_day * DAY_MINUTES + quiet->from_minute;
    int64_t until = INT64_C(1) * quiet->until_day * DAY_MINUTES + quiet->until_minute;
    return from <= minute && minute < until;
}

bool verbook_is_quiet(const verbook_setup *setup, uint64_t now_s) {
    int64_t utc = now_s & INT64_MAX;
    int32_t day = eutime_local_day(utc, setup->base_offset_s);
    int64_t minute = (utc + eutime_offset_s(utc, setup->base_offset_s)) / MINUTE_S;
    int64_t minute_of_day = minute - INT64_C(1) * day * DAY_MINUTES;
    uint32_t minute_of_week = (INT64_C(1) * eutime_weekday(day) * DAY_MINUTES + minute_of_day) & UINT16_MAX;
    for (uint32_t index = 0; index < setup->weekly_count; index++) {
        if (is_weekly(&setup->weekly[index], minute_of_week)) return true;
    }
    for (uint32_t index = 0; index < setup->dates_count; index++) {
        if (is_between(&setup->dates[index], minute)) return true;
    }
    return false;
}

bool verbook_has_a_time(uint64_t now_s) {
    return now_s / DAY_S >= FIRST_DAY && now_s / DAY_S < AFTER_LAST_DAY;
}

verbook_rc verbook_frozen(const verbook *book, const verbook_setup *setup, uint64_t now_s, bool in_spite_of) {
    static const verbook_rc answers[VERBOOK_FREEZERS] = {VERBOOK_FROZEN_BY_PERSON, VERBOOK_FROZEN_BY_FACTORY,
                                                         VERBOOK_FROZEN_BY_UNSTEADY_TEST};
    if (!verbook_has_a_time(now_s)) return VERBOOK_NO_SUCH_TIME;
    for (uint32_t index = 0; index < VERBOOK_FREEZERS; index++) {
        if ((book->freezers >> index & 1u) != 0) return answers[index];
    }
    return !in_spite_of && verbook_is_quiet(setup, now_s) ? VERBOOK_QUIET_TIME : VERBOOK_DONE;
}

static verbook_rc set_freezer(verbook *book, verbook_freezer freezer, uint64_t person, bool frozen) {
    uint32_t bit;
    if (freezer < VERBOOK_BY_PERSON || freezer > VERBOOK_BY_UNSTEADY_TEST) return VERBOOK_NO_SUCH_FREEZER;
    if (freezer == VERBOOK_BY_PERSON && person == 0) return VERBOOK_NO_PERSON;
    bit = 1u << (freezer - VERBOOK_BY_PERSON);
    if (((book->freezers & bit) != 0) == frozen) return VERBOOK_IS_SO_ALREADY;
    book->freezers ^= bit;
    return VERBOOK_DONE;
}

verbook_rc verbook_freeze(verbook *book, verbook_freezer freezer, uint64_t person) {
    return set_freezer(book, freezer, person, true);
}

verbook_rc verbook_thaw(verbook *book, verbook_freezer freezer, uint64_t person) {
    return set_freezer(book, freezer, person, false);
}
