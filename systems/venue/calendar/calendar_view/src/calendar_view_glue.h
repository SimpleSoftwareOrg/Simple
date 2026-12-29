#ifndef SYSTEMS_VENUE_CALENDAR_CALENDAR_VIEW_SRC_CALENDAR_VIEW_GLUE_H
#define SYSTEMS_VENUE_CALENDAR_CALENDAR_VIEW_SRC_CALENDAR_VIEW_GLUE_H

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#include "lib/base/core/str.h"
#include "lib/rt/evcontract/evcontract.h"
#include "lib/view/rows/rows.h"
#include "lib/view/words/words.h"
#include "systems/venue/calendar/calendar_view/calendar_view.h"

enum { CALENDAR_VIEW_ISO_BYTES = 20, CALENDAR_VIEW_UUID_BYTES = 36 };

typedef struct calendar_view_subject {
    const calendar_answered *answered;
    const calendar_content_answered *content_answered;
    const venue_calendar_calendar *calendar;
    const venue_calendar_content *content;
    calendar_view_scratch *scratch;
    core_str_t text;
    int64_t now_utc;
    bool *invalid;
} calendar_view_subject;

typedef struct calendar_view_plan {
    rows_fill_fn fill;
    uint8_t is_error;
    uint8_t reserved[7];
} calendar_view_plan;

__attribute__((warn_unused_result)) unsigned char *calendar_view_emit_call_reply(ev_out *out, const call_reply *event, uint32_t tail_bytes);
__attribute__((warn_unused_result)) const venue_calendar_calendar *calendar_view_read_calendar(const ev_view *view);
__attribute__((warn_unused_result)) const venue_calendar_content *calendar_view_read_content(const ev_view *view);

void calendar_view_on_calendar_answered(const ev_view *view, const ev_head *head, const calendar_answered *event, ev_out *out);
void calendar_view_on_calendar_content_answered(const ev_view *view, const ev_head *head,
                                                const calendar_content_answered *event, ev_out *out);
__attribute__((warn_unused_result)) calendar_view_plan calendar_view_plan_for(const calendar_view_subject *subject, uint32_t tail_bytes);

void calendar_view_fill_bad_arguments(rows *builder, const void *subject);
void calendar_view_fill_broken(rows *builder, const void *subject);
void calendar_view_fill_invalid(rows *builder, const void *subject);
void calendar_view_fill_upcoming(rows *builder, const void *subject);
void calendar_view_fill_find(rows *builder, const void *subject);
void calendar_view_fill_series(rows *builder, const void *subject);
void calendar_view_fill_content(rows *builder, const void *subject);

__attribute__((warn_unused_result)) int64_t calendar_view_seconds_of(int64_t time_us);
void calendar_view_iso(char out[CALENDAR_VIEW_ISO_BYTES], int64_t seconds);
void calendar_view_put_span(rows *builder, int64_t start_utc, int64_t end_utc);
__attribute__((warn_unused_result)) bool calendar_view_put_plain(rows *builder, uint8_t key, core_str_t text);
__attribute__((warn_unused_result)) core_str_t calendar_view_padded(const char *bytes, size_t capacity);
__attribute__((warn_unused_result)) bool calendar_view_valid_utf8(core_str_t text);
__attribute__((warn_unused_result)) const venue_calendar_brand *calendar_view_brand_record(const venue_calendar_calendar *calendar, uint8_t brand);

void calendar_view_data_minutes(rows *builder, uint8_t key, int64_t utc);
void calendar_view_data_kind(rows *builder, uint8_t kind);
void calendar_view_data_state(rows *builder, const calendar_event_set *core);
void calendar_view_data_series(rows *builder, const venue_calendar_calendar *calendar, const uint8_t series[16]);
void calendar_view_data_link(rows *builder, uint8_t key, int64_t day);

enum { CALENDAR_VIEW_WEEK_NONE = 0, CALENDAR_VIEW_WEEK_BEFORE = 1, CALENDAR_VIEW_WEEK_THIS = 2, CALENDAR_VIEW_WEEK_NEXT = 3, CALENDAR_VIEW_WEEK_LATER = 4 };

void calendar_view_fact_day(rows *builder, uint8_t key, int64_t day);
void calendar_view_fact_moment(rows *builder, uint8_t key, int64_t utc);
void calendar_view_fact_title(rows *builder, const venue_calendar_entry *entry);
void calendar_view_fact_state(rows *builder, const calendar_event_set *core);
void calendar_view_fact_kind(rows *builder, uint8_t kind);
__attribute__((warn_unused_result)) uint8_t calendar_view_upcoming_facts(rows *builder, const calendar_view_upcoming_read *read,
                                                                         const venue_calendar_entry *entry, uint8_t last_week);

__attribute__((warn_unused_result)) core_str_t calendar_view_night_shown(core_str_t text);
void calendar_view_night_texts(rows *builder, const calendar_view_night_read *read, const venue_calendar_entry *event);
void calendar_view_night_tickets(rows *builder, const calendar_view_night_read *read, const venue_calendar_entry *event);
void calendar_view_night_notes(rows *builder, const calendar_view_night_read *read, const venue_calendar_entry *event);

__attribute__((warn_unused_result)) size_t calendar_view_matches(const calendar_view_subject *subject);
__attribute__((warn_unused_result)) size_t calendar_view_listed_series(const calendar_view_subject *subject);
void calendar_view_put_json_string(rows *builder, const calendar_view_subject *subject, core_str_t text);
void calendar_view_put_json_literal(rows *builder, const calendar_view_subject *subject, const char *literal);

#endif
