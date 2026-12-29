#ifndef SYSTEMS_VENUE_CALENDAR_CAL_SRC_CAL_GLUE_H
#define SYSTEMS_VENUE_CALENDAR_CAL_SRC_CAL_GLUE_H

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#include "lib/base/core/str.h"
#include "lib/rt/evcontract/evcontract.h"
#include "systems/venue/calendar/cal/cal.h"
#include "systems/venue/shared/venue_calendar/venue_calendar.h"
#include "systems/venue/shared/venue_calendar_content/venue_calendar_content.h"

enum { CAL_ID_BYTES = 16, CAL_REMOVES_MAX = CALENDAR_GAP_REMOVES_MAX, CAL_NO_PROBLEM = 0 };

__attribute__((warn_unused_result)) const venue_calendar_calendar *cal_read_calendar(const ev_view *view);
__attribute__((warn_unused_result)) const venue_calendar_content *cal_read_content(const ev_view *view);

__attribute__((warn_unused_result)) bool cal_emit_calendar_event_set(ev_out *out, const calendar_event_set *event);
__attribute__((warn_unused_result)) unsigned char *cal_emit_calendar_event_named(ev_out *out, const calendar_put_name *event, uint32_t tail_bytes);
__attribute__((warn_unused_result)) unsigned char *cal_emit_calendar_event_slugged(ev_out *out, const calendar_put_name *event, uint32_t tail_bytes);
__attribute__((warn_unused_result)) unsigned char *cal_emit_calendar_brand_set(ev_out *out, const calendar_brand_set *event, uint32_t tail_bytes);
__attribute__((warn_unused_result)) bool cal_emit_calendar_event_removed(ev_out *out, const calendar_drop_event *event);
__attribute__((warn_unused_result)) bool cal_emit_calendar_rejected(ev_out *out, const calendar_rejected *event);
__attribute__((warn_unused_result)) bool cal_emit_calendar_event_series_set(ev_out *out, const calendar_put_event_series *event);
__attribute__((warn_unused_result)) unsigned char *cal_emit_calendar_series_set(ev_out *out, const calendar_put_series *event, uint32_t tail_bytes);
__attribute__((warn_unused_result)) bool cal_emit_calendar_series_removed(ev_out *out, const calendar_drop_series *event);
__attribute__((warn_unused_result)) unsigned char *cal_emit_calendar_event_content_set(ev_out *out, const calendar_event_content_set *event,
                                                                                       uint32_t tail_bytes);
__attribute__((warn_unused_result)) unsigned char *cal_emit_calendar_event_tickets_set(ev_out *out, const calendar_event_tickets_set *event,
                                                                                       uint32_t tail_bytes);
__attribute__((warn_unused_result)) unsigned char *cal_emit_calendar_event_images_set(ev_out *out, const calendar_event_images_set *event,
                                                                                      uint32_t tail_bytes);

void cal_on_put_event(const ev_view *view, const ev_head *head, const calendar_put_event *event, ev_out *out);
void cal_on_put_name(const ev_view *view, const ev_head *head, const calendar_put_name *event, ev_out *out);
void cal_on_put_slug(const ev_view *view, const ev_head *head, const calendar_put_name *event, ev_out *out);
void cal_on_put_brand(const ev_view *view, const ev_head *head, const calendar_put_brand *event, ev_out *out);
void cal_on_drop_event(const ev_view *view, const ev_head *head, const calendar_drop_event *event, ev_out *out);
void cal_on_put_event_series(const ev_view *view, const ev_head *head, const calendar_put_event_series *event, ev_out *out);
void cal_on_put_series(const ev_view *view, const ev_head *head, const calendar_put_series *event, ev_out *out);
void cal_on_drop_series(const ev_view *view, const ev_head *head, const calendar_drop_series *event, ev_out *out);
void cal_on_drop_event_gap(const ev_view *view, const ev_head *head, const calendar_drop_event_gap *event, ev_out *out);
void cal_on_drop_series_gap(const ev_view *view, const ev_head *head, const calendar_drop_event_gap *event, ev_out *out);
void cal_on_put_content(const ev_view *view, const ev_head *head, const calendar_put_content *event, ev_out *out);
void cal_on_put_tickets(const ev_view *view, const ev_head *head, const calendar_put_tickets *event, ev_out *out);
void cal_on_put_images(const ev_view *view, const ev_head *head, const calendar_put_images *event, ev_out *out);

__attribute__((warn_unused_result)) bool cal_all_zero(const void *bytes, size_t count);
__attribute__((warn_unused_result)) bool cal_text_valid(core_str_t text);
__attribute__((warn_unused_result)) bool cal_utf8_no_nul(const unsigned char *bytes, size_t count);
__attribute__((warn_unused_result)) bool cal_tail_text(const ev_view *view, uint32_t bytes, core_str_t *text);
__attribute__((warn_unused_result)) bool cal_brand_tail(const ev_view *view, const calendar_put_brand *event, core_str_t *name, core_str_t *url);
__attribute__((warn_unused_result)) bool cal_padded_equal(const char *stored, size_t cap, core_str_t text);
__attribute__((warn_unused_result)) bool cal_events_full(const venue_calendar_calendar *calendar);
__attribute__((warn_unused_result)) bool cal_series_full(const venue_calendar_calendar *calendar);
__attribute__((warn_unused_result)) uint8_t cal_core_problem(const venue_calendar_calendar *calendar, const calendar_put_event *event);
__attribute__((warn_unused_result)) uint8_t cal_brand_problem(const calendar_put_brand *event, core_str_t name, core_str_t url);
__attribute__((warn_unused_result)) bool cal_reject(ev_out *out, const uint8_t *subject, uint8_t reason);
__attribute__((warn_unused_result)) bool cal_emit_text_fact(ev_out *out, const calendar_put_name *event, core_str_t text, bool slug);

#endif
