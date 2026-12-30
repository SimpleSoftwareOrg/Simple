#include <stdbool.h>
#include <stdint.h>
#include <string.h>

#include "lib/base/core/buf.h"
#include "systems/venue/staff/view_shifts/src/view_shifts_glue.h"

enum { FACTS_NAME_BYTES = 128 };

static void facts_name(rows *builder, uint8_t key, const venue_calendar_entry *event) {
    char place[FACTS_NAME_BYTES];
    core_buf_t name;
    CORE_BUF_START(&name, place);
    if (event == NULL) return;
    view_shifts_put_name(&name, event->name, sizeof event->name);
    if (core_buf_len(&name) > 0) rows_text_data(builder, key, core_buf_str(&name));
}

static void facts_moment(rows *builder, uint8_t key, int64_t utc) {
    rows_unsigned_data(builder, key, utc < 0 ? 0u : (uint64_t)utc);
}

static void facts_position(rows *builder, const view_shifts_subject *subject, uint8_t number) {
    const shifts_position *position = shifts_position_of(subject->roster, number);
    core_str_t name = position == NULL ? (core_str_t){0} : view_shifts_padded(position->name, sizeof position->name);
    if (name.len > 0) rows_text_data(builder, VIEW_SHIFTS_KEY_POSITION_NAME, name);
    rows_unsigned_data(builder, VIEW_SHIFTS_KEY_POSITION_NUMBER, number);
}

static const char *facts_near(const view_shifts_subject *subject, const shifts_event *event) {
    words_span span = {.start_utc = event->start_utc, .end_utc = event->end_utc};
    const char *near = words_near_span(span, subject->now_utc, VENUE_CALENDAR_UTC_OFFSET_S);
    if (near == NULL) return "other";
    if (core_str_eq(core_str_from_cstr(near), core_str_from_cstr("Tomorrow"))) return "tomorrow";
    return core_str_eq(core_str_from_cstr(near), core_str_from_cstr("Tonight")) ? "tonight" : "today";
}

static void facts_when(rows *builder, const view_shifts_subject *subject, const shifts_person_shift *item) {
    int32_t night = view_shifts_night_of(&item->event);
    bool lost = item->event.state == SHIFTS_STATE_ORPHAN;
    bool dated = !lost || view_shifts_lost_night(subject, &item->event);
    rows_text_data(builder, VIEW_SHIFTS_KEY_NEAR, core_str_from_cstr(dated ? facts_near(subject, &item->event) : "other"));
    rows_unsigned_data(builder, VIEW_SHIFTS_KEY_FROM_BEFORE, dated && view_shifts_runs_since_before(subject, item) ? 1u : 0u);
    if (dated) rows_unsigned_data(builder, VIEW_SHIFTS_KEY_NIGHT_DAY, night < 0 ? 0u : (uint64_t)night);
    if (lost) return;
    facts_moment(builder, VIEW_SHIFTS_KEY_START_AT, item->shift.start_utc);
    facts_moment(builder, VIEW_SHIFTS_KEY_END_AT, item->shift.end_utc);
}

static void facts_other(rows *builder, const shifts_person_shift *item, const shifts_person_shift *other) {
    if (memcmp(other->event.identity, item->event.identity, STAFF_ID_BYTES) != 0) facts_name(builder, VIEW_SHIFTS_KEY_OVERLAP_TITLE, other->event.calendar);
    facts_moment(builder, VIEW_SHIFTS_KEY_OVERLAP_START_AT, other->shift.start_utc);
    facts_moment(builder, VIEW_SHIFTS_KEY_OVERLAP_END_AT, other->shift.end_utc);
}

static void facts_link(rows *builder, const shifts_event *event) {
    char place[FACTS_NAME_BYTES];
    char date[WORDS_DATE_BYTES];
    core_buf_t link;
    CORE_BUF_START(&link, place);
    if (event->calendar == NULL) return;
    core_buf_put_str(&link, core_str_from_cstr("night:"));
    core_buf_put_str(&link, (core_str_t){date, words_date_text(view_shifts_night_of(event), date, sizeof date)});
    rows_text_data(builder, VIEW_SHIFTS_KEY_TO_NIGHT, core_buf_str(&link));
}

void view_shifts_facts(rows *builder, const view_shifts_subject *subject, const shifts_person_shift *item, const shifts_person_shift *other) {
    facts_name(builder, VIEW_SHIFTS_KEY_EVENT_TITLE, item->event.calendar);
    facts_position(builder, subject, item->shift.position);
    facts_when(builder, subject, item);
    facts_link(builder, &item->event);
    if (other != NULL) facts_other(builder, item, other);
}
