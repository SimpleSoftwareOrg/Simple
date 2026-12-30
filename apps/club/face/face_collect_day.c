#include "apps/club/face/face_collect_day.h"

#include "apps/club/face/face_collect_bar.h"
#include "apps/club/face/face_collect_keys.h"
#include "apps/club/face/face_collect_knowhow.h"
#include "apps/club/face/face_collect_money.h"
#include "apps/club/face/face_collect_posts.h"
#include "apps/club/face/face_collect_system.h"
#include "apps/club/face/looks.h"
#include "lib/base/core/narrow.h"
#include "lib/fmt/eutime/eutime.h"
#include "lib/view/words/words.h"
#include "systems/venue/shared/venue_calendar/venue_calendar.h"
#include "systems/venue/shared/venue_calendar_content/venue_calendar_content.h"
#include "systems/venue/shared/venue_people/venue_people.h"
#include "systems/venue/staff/shifts/shifts.h"

static const void *day_calendar(const face_day_from *from) {
    return from->state(from->context, "venue.calendar", sizeof(venue_calendar_calendar));
}

static const json_value_t *day_given(const face_day_ask *ask, const char *name) {
    return json_obj_get(ask->arguments, core_str_from_cstr(name));
}

static bool day_night(const json_value_t *given, int32_t *night) {
    core_str_t text = {0};
    return json_get_str(given, &text) && eutime_day_from_text(text, night) && *night > 0;
}

static bool day_number(const json_value_t *given, int64_t least, int64_t most, int64_t *value) {
    return json_get_i64(given, value) && *value >= least && *value <= most;
}

static bool day_upcoming_which(const face_day_ask *ask, calendar_view_upcoming_read *read) {
    const json_value_t *later = day_given(ask, "later");
    const json_value_t *past = day_given(ask, "past");
    int64_t days = 0;
    if (later != NULL && !day_number(later, 0, 1, &days)) return false;
    if (past != NULL && (later != NULL || !day_number(past, 1, 1, &days))) return false;
    read->days = CALENDAR_VIEW_EVERY_DAY;
    if (later != NULL) read->days = days == 0 ? CALENDAR_VIEW_FROM_THIS_DAY : CALENDAR_VIEW_LATER_DAYS;
    if (past != NULL) read->days = CALENDAR_VIEW_PAST_DAYS;
    return true;
}

static bool day_upcoming_asked(const face_day_ask *ask, calendar_view_upcoming_read *read) {
    const json_value_t *limit = day_given(ask, "limit");
    int64_t most = CALENDAR_VIEW_LIMIT_MAX;
    if (limit != NULL && !day_number(limit, 1, CALENDAR_VIEW_LIMIT_MAX, &most)) return false;
    read->rows = core_at_most_u8(ask->rows < most ? ask->rows : (uint64_t)most, CALENDAR_VIEW_LIMIT_MAX);
    return day_upcoming_which(ask, read);
}

static bool day_upcoming(const face_day_from *from, const face_day_ask *ask, face_day_answer *answer) {
    calendar_view_upcoming_read read = {.calendar = day_calendar(from), .scratch = &from->scratch->calendar, .now_utc = ask->now_utc};
    if (!day_upcoming_asked(ask, &read)) return false;
    if (ask->after.len > 0) answer->gone = !calendar_view_upcoming_before(&read, ask->after, &read.before);
    answer->before = read.before;
    return calendar_view_upcoming_collect(&read, answer->place, answer->capacity, &answer->bytes);
}

static bool day_one_night(const face_day_from *from, const face_day_ask *ask, face_day_answer *answer) {
    calendar_view_night_read read = {.calendar = day_calendar(from),
                                     .content = from->state(from->context, "venue.calendar_content", sizeof(venue_calendar_content)),
                                     .scratch = &from->scratch->calendar,
                                     .now_utc = ask->now_utc};
    if (read.content == NULL || !day_night(day_given(ask, "night"), &read.night)) return false;
    return calendar_view_night_collect(&read, answer->place, answer->capacity, &answer->bytes);
}

static bool day_line_up_due(const face_day_from *from, const face_day_ask *ask, face_day_answer *answer) {
    calendar_view_line_up_due_read read = {.calendar = day_calendar(from),
                                           .content = from->state(from->context, "venue.calendar_content", sizeof(venue_calendar_content)),
                                           .scratch = &from->scratch->calendar,
                                           .now_utc = ask->now_utc};
    if (!ask->owner || ask->viewer || read.calendar == NULL || read.content == NULL) return false;
    return calendar_view_line_up_due_collect(&read, answer->place, answer->capacity, &answer->bytes);
}

static bool day_mine_next(const json_value_t *next, view_shifts_mine_read *read) {
    int64_t one = 0;
    if (!day_number(next, 1, 1, &one)) return false;
    read->only_next = true;
    read->from_night = words_shown_day(read->now_utc, VENUE_CALENDAR_UTC_OFFSET_S) + 1;
    read->to_night = read->from_night + VIEW_SHIFTS_RANGE_NIGHTS - 1;
    return true;
}

static bool day_mine_days(const json_value_t *days, bool tonight_drawn, view_shifts_mine_read *read) {
    int64_t count = 0;
    if (!day_number(days, 1, VIEW_SHIFTS_MINE_NIGHTS, &count)) return false;
    uint8_t nights = core_at_most_u8((uint64_t)count, VIEW_SHIFTS_MINE_NIGHTS);
    read->from_night = words_shown_day(read->now_utc, VENUE_CALENDAR_UTC_OFFSET_S) + (tonight_drawn ? 1 : 0);
    read->to_night = read->from_night + nights - 1;
    read->earlier = tonight_drawn ? VIEW_SHIFTS_EARLIER_UNTOLD : VIEW_SHIFTS_EARLIER_RUNNING;
    return true;
}

static bool day_mine_nights(const face_day_ask *ask, view_shifts_mine_read *read) {
    const json_value_t *night = day_given(ask, "night");
    const json_value_t *days = day_given(ask, "days");
    const json_value_t *next = day_given(ask, "next");
    uint32_t given = (night != NULL ? 1u : 0u) + (days != NULL ? 1u : 0u) + (next != NULL ? 1u : 0u);
    if (given == 0) return true;
    if (given > 1) return false;
    if (next != NULL) return day_mine_next(next, read);
    if (days != NULL) return day_mine_days(days, ask->tonight_drawn, read);
    if (!day_night(night, &read->from_night)) return false;
    read->to_night = read->from_night;
    return true;
}

static bool day_mine(const face_day_from *from, const face_day_ask *ask, face_day_answer *answer) {
    if (ask->viewer) return true;
    rows_start start = {.after = ask->after};
    view_shifts_mine_read read = {.roster = from->state(from->context, "staff.roster", sizeof(shifts_roster)),
                                  .calendar = day_calendar(from),
                                  .people = from->state(from->context, "venue.people", sizeof(venue_people_people)),
                                  .scratch = &from->scratch->shifts,
                                  .now_utc = ask->now_utc,
                                  .person = ask->person,
                                  .rows = ask->rows,
                                  .names_lost = true,
                                  .overlaps = &from->scratch->overlaps,
                                  .start = &start};
    if (!day_mine_nights(ask, &read) || !view_shifts_mine_collect(&read, answer->place, answer->capacity, &answer->bytes)) return false;
    answer->gone = ask->after.len > 0 && !start.found;
    answer->before = start.before;
    return true;
}

bool face_day_works_tonight(const face_day_from *from, const face_day_ask *ask) {
    shifts_reader reader = {.roster = from->state(from->context, "staff.roster", sizeof(shifts_roster)), .calendar = day_calendar(from)};
    int32_t tonight = words_shown_day(ask->now_utc, VENUE_CALENDAR_UTC_OFFSET_S);
    shifts_query query = {.person = ask->person, .from_utc = INT64_MIN, .to_utc = INT64_MAX,
                          .event_from_utc = eutime_local_to_utc(tonight, WORDS_NIGHT_OVER_S, VENUE_CALENDAR_UTC_OFFSET_S),
                          .event_to_utc = eutime_local_to_utc(tonight + 1, WORDS_NIGHT_OVER_S, VENUE_CALENDAR_UTC_OFFSET_S)};
    return reader.roster != NULL && reader.calendar != NULL && shifts_of_person(&reader, &query, NULL, 0) > 0;
}

static bool day_of_a_system(const face_day_from *from, const face_day_ask *ask, face_day_answer *answer) {
    if (face_is_keys(ask->look)) return face_collect_keys(ask, answer);
    if (face_is_system(ask->look)) return face_collect_system(ask, answer);
    if (face_is_posts(ask->look)) return face_collect_posts(from, ask, answer);
    if (face_is_money(ask->look)) return face_collect_money(from, ask, answer);
    return face_is_knowhow(ask->look) ? face_collect_knowhow(from, ask, answer) : face_collect_bar(from, ask, answer);
}

bool face_collect_day(const face_day_from *from, const face_day_ask *ask, face_day_answer *answer) {
    if (answer == NULL) return false;
    answer->bytes = 0;
    answer->before = 0;
    answer->gone = false;
    if (from == NULL || from->state == NULL || from->scratch == NULL || ask == NULL) return false;
    if (ask->look == &club_look_calendar_upcoming) return day_upcoming(from, ask, answer);
    answer->gone = ask->after.len > 0;
    if (ask->look == &club_look_calendar_night) return day_one_night(from, ask, answer);
    if (ask->look == &club_look_calendar_line_up_due) return day_line_up_due(from, ask, answer);
    if (ask->look == &club_look_shifts_mine) return day_mine(from, ask, answer);
    return day_of_a_system(from, ask, answer);
}
