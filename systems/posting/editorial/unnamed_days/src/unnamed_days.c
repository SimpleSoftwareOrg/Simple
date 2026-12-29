#include "systems/posting/editorial/unnamed_days/unnamed_days.h"

#include <string.h>

#include "systems/posting/editorial/posting_values/posting_values.h"
#include "systems/posting/editorial/posting_when/posting_when.h"
#include "systems/posting/editorial/text_dates/text_dates.h"

enum { UNNAMED_DAYS_SAID = 3 };

static const char UNNAMED_DAYS_CUT[] =
    "The text has more dates than are checked here: look at the others yourself, and name their nights with `events`.";

static const char UNNAMED_DAY_ASKS[] =
    ". If the calendar has an event on that day, name it with `events`, or nobody is told when it changes.";
static const char UNNAMED_DAYS_ASK[] =
    ". If the calendar has events on those days, name them with `events`, or nobody is told when they change.";

static const char UNNAMED_DAYS_LEAD[] = "The text speaks of ";
static const char UNNAMED_DAYS_NEXT[] = ", of ";
static const char UNNAMED_DAYS_LAST[] = " and of ";
static const char UNNAMED_DAYS_MORE[] = " and of more days";

_Static_assert(sizeof UNNAMED_DAY_ASKS <= sizeof UNNAMED_DAYS_ASK && sizeof UNNAMED_DAYS_NEXT <= sizeof UNNAMED_DAYS_LAST,
               "the words for several days are the longer ones");
_Static_assert(sizeof UNNAMED_DAYS_LEAD + UNNAMED_DAYS_SAID * (POSTING_WHEN_DAY_BYTES + sizeof UNNAMED_DAYS_LAST) + sizeof UNNAMED_DAYS_MORE +
                       sizeof UNNAMED_DAYS_ASK + sizeof UNNAMED_DAYS_CUT <= UNNAMED_DAYS_BYTES,
               "the longest question about unnamed days fits the room that the header promises, besides its lead");

typedef struct unnamed_days_found {
    int32_t days[TEXT_DATES_MOST];
    uint32_t count;
    bool is_cut;
} unnamed_days_found;

static int64_t unnamed_local_day(const week_watch_state *week, int64_t utc) {
    return posting_zone_floor_div(utc + posting_zone_offset_s(&week->zone, utc), POSTING_ZONE_SECONDS_PER_DAY);
}

static const week_watch_event *unnamed_event_of(const week_watch_state *week, const uint8_t *event_id) {
    for (uint32_t index = 0; index < WEEK_WATCH_EVENTS; index++) {
        const week_watch_event *event = &week->events[index];
        if (event->has_core != 0 && memcmp(event->event_id, event_id, WEEK_WATCH_ID_BYTES) == 0) return event;
    }
    return NULL;
}

static bool unnamed_covers(const week_watch_state *week, const week_watch_event *event, int32_t day) {
    if (event == NULL) return true;
    return day >= unnamed_local_day(week, event->start_utc) && day <= unnamed_local_day(week, event->end_utc);
}

static bool unnamed_is_named(const unnamed_days_ask *ask, int32_t day) {
    for (uint32_t index = 0; index < ask->count; index++) {
        const uint8_t *event_id = ask->event_ids + (size_t)index * WEEK_WATCH_ID_BYTES;
        if (unnamed_covers(ask->week, unnamed_event_of(ask->week, event_id), day)) return true;
    }
    return false;
}

static bool unnamed_is_followed(const unnamed_days_ask *ask, int32_t day) {
    const int64_t first = unnamed_local_day(ask->week, ask->start_utc);
    if (day < unnamed_local_day(ask->week, ask->now_utc)) return true;
    if (day >= first && day < first + WEEK_WATCH_DAYS) return true;
    return unnamed_is_named(ask, day);
}

static int32_t unnamed_near_day(const unnamed_days_ask *ask) {
    const int64_t day = unnamed_local_day(ask->week, ask->start_utc);
    int32_t near_day = 0;
    if (day < 0) return 0;
    if (day > POSTING_ZONE_LAST_DAY || !posting_values_narrow_i32(day, &near_day)) return POSTING_ZONE_LAST_DAY;
    return near_day;
}

__attribute__((noinline)) static void unnamed_find(const unnamed_days_ask *ask, unnamed_days_found *found) {
    const text_dates_ask question = {.text = ask->text, .near_day = unnamed_near_day(ask)};
    text_dates_out dates;
    text_dates_find(&question, &dates);
    found->count = 0;
    found->is_cut = dates.is_cut != 0u;
    for (uint32_t index = 0; index < dates.count && index < TEXT_DATES_MOST; index++) {
        if (unnamed_is_followed(ask, dates.finds[index].local_day)) continue;
        found->days[found->count] = dates.finds[index].local_day;
        found->count += 1u;
    }
}

static void unnamed_put_day(posting_view_buf *words, int32_t local_day) {
    posting_when_moment moment = {.weekday = posting_zone_weekday(local_day), .is_local = 1u};
    int32_t year = 0;
    posting_zone_civil_from_day(local_day, &year, &moment.month, &moment.day);
    if (year < POSTING_ZONE_FIRST_YEAR || year > POSTING_ZONE_LAST_YEAR || !posting_values_narrow_u16((size_t)year, &moment.year)) return;
    posting_when_put_day(words, &moment);
}

static void unnamed_put_days(posting_view_buf *words, const unnamed_days_found *found) {
    const uint32_t said = found->count < UNNAMED_DAYS_SAID ? found->count : UNNAMED_DAYS_SAID;
    for (uint32_t index = 0; index < said; index++) {
        if (index > 0) posting_view_buf_cstr(words, index + 1u == found->count ? UNNAMED_DAYS_LAST : UNNAMED_DAYS_NEXT);
        unnamed_put_day(words, found->days[index]);
    }
    if (found->count > said) posting_view_buf_cstr(words, UNNAMED_DAYS_MORE);
}

static void unnamed_put_question(posting_view_buf *words, const unnamed_days_found *found) {
    posting_view_buf_cstr(words, UNNAMED_DAYS_LEAD);
    unnamed_put_days(words, found);
    posting_view_buf_cstr(words, found->count == 1u ? UNNAMED_DAY_ASKS : UNNAMED_DAYS_ASK);
}

void unnamed_days_put(posting_view_buf *words, const unnamed_days_ask *ask) {
    unnamed_days_found found;
    if (ask->week == NULL || ask->text.len == 0 || ask->start_utc <= 0) return;
    unnamed_find(ask, &found);
    if (found.count == 0 && !found.is_cut) return;
    posting_view_buf_cstr(words, ask->lead);
    if (found.count > 0) unnamed_put_question(words, &found);
    if (found.count > 0 && found.is_cut) posting_view_buf_cstr(words, " ");
    if (found.is_cut) posting_view_buf_cstr(words, UNNAMED_DAYS_CUT);
}
