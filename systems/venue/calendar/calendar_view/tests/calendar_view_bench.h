#ifndef SYSTEMS_VENUE_CALENDAR_CALENDAR_VIEW_TESTS_CALENDAR_VIEW_BENCH_H
#define SYSTEMS_VENUE_CALENDAR_CALENDAR_VIEW_TESTS_CALENDAR_VIEW_BENCH_H

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#include "lib/base/core/str.h"
#include "lib/rt/evtest/evtest.h"
#include "lib/view/rows/rows.h"
#include "systems/venue/calendar/calendar_view/calendar_view.h"

enum {
    VB_NOON_DEC_4 = 1796378400,
    VB_START = 1796414400,
    VB_END = 1796443200,
    VB_HOUR = 3600,
    VB_DAY = 86400,
    VB_BOOK_BYTES = 70000,
    VB_TEXT_MAX = 4096,
    VB_SCRATCH_BYTES = sizeof(calendar_view_scratch)
};

typedef struct vb_direct_run {
    unsigned char bytes[VB_BOOK_BYTES];
    uint32_t reserved_bytes;
    uint16_t reserved_kind;
    uint32_t reserves;
    uint32_t commits;
    uint32_t scratch_bytes;
    bool without_state;
    bool without_scratch;
} vb_direct_run;

typedef struct vb_reply {
    bool is_error;
    const char *text;
} vb_reply;

__attribute__((warn_unused_result)) bool calendar_view_vb_open(void);
__attribute__((warn_unused_result)) bool vb_reset(void);
__attribute__((warn_unused_result)) const evtest *calendar_view_vb_get(void);
__attribute__((warn_unused_result)) bool vb_standard(void);
__attribute__((warn_unused_result)) bool vb_brand(uint8_t brand, const char *name, const char *url_base);
__attribute__((warn_unused_result)) venue_calendar_entry *vb_event(uint32_t number, int64_t start_utc, int64_t end_utc, const char *name);
__attribute__((warn_unused_result)) bool vb_published(uint32_t number, int64_t start_utc, int64_t end_utc, const char *name);
__attribute__((warn_unused_result)) bool vb_series(uint32_t number, const char *name);
__attribute__((warn_unused_result)) bool vb_link(uint32_t event, uint32_t series);
void vb_event_id(uint8_t identity[16], uint32_t number);
void vb_series_id(uint8_t identity[16], uint32_t number);
__attribute__((warn_unused_result)) venue_calendar_calendar *vb_staged(void);
__attribute__((warn_unused_result)) venue_calendar_content *vb_staged_content(void);
__attribute__((warn_unused_result)) evtest_rc calendar_view_vb_publish(void);
void vb_set_now(int64_t seconds);
void vb_set_time_us(int64_t time_us);
__attribute__((warn_unused_result)) int32_t calendar_view_vb_day(const char *text);

__attribute__((warn_unused_result)) calendar_answered calendar_view_vb_answered(uint16_t tool, uint8_t outcome);
__attribute__((warn_unused_result)) calendar_answered vb_upcoming(uint8_t limit, uint8_t brand);
__attribute__((warn_unused_result)) calendar_answered vb_find(const char *from_date, const char *to_date);
__attribute__((warn_unused_result)) calendar_answered vb_date(const char *date);
__attribute__((warn_unused_result)) calendar_answered vb_list_series(void);
__attribute__((warn_unused_result)) calendar_content_answered vb_content(uint32_t number);
__attribute__((warn_unused_result)) evtest_rc calendar_view_vb_deliver(const calendar_answered *answered, const char *tail, bool stored);
__attribute__((warn_unused_result)) evtest_rc calendar_view_vb_deliver_content(const calendar_content_answered *answered, const char *tail, bool stored);
__attribute__((warn_unused_result)) evtest_rc calendar_view_vb_deliver_bytes(const calendar_answered *answered, const unsigned char *tail, uint32_t length);
__attribute__((warn_unused_result)) bool calendar_view_vb_rendered(core_str_t *text, bool *is_error);
__attribute__((warn_unused_result)) bool vb_shows(const calendar_answered *answered);
__attribute__((warn_unused_result)) bool vb_shows_content(const calendar_content_answered *answered);
__attribute__((warn_unused_result)) bool vb_shows_stored(const calendar_answered *answered);
__attribute__((warn_unused_result)) const char *calendar_view_vb_text(void);
__attribute__((warn_unused_result)) size_t vb_text_bytes(void);
__attribute__((warn_unused_result)) bool vb_is_error(void);
__attribute__((warn_unused_result)) bool vb_text_is(const char *expected);
__attribute__((warn_unused_result)) bool vb_reply_is(const calendar_answered *answered, const char *tail, const vb_reply *reply);
__attribute__((warn_unused_result)) bool vb_content_reply_is(const calendar_content_answered *answered, const char *tail, const vb_reply *reply);
__attribute__((warn_unused_result)) bool vb_stored_reply_is(const calendar_answered *answered, const char *tail, const vb_reply *reply);
__attribute__((warn_unused_result)) bool vb_payload_is(const unsigned char *payload, uint32_t bytes, const vb_reply *reply, core_str_t text);
__attribute__((warn_unused_result)) size_t vb_lines(void);
__attribute__((warn_unused_result)) bool vb_has(const char *part);
__attribute__((warn_unused_result)) const char *vb_last_line(void);

void calendar_view_vb_direct(const calendar_answered *answered, const char *tail, uint32_t tail_bytes, vb_direct_run *run);
void calendar_view_vb_direct_content(const calendar_content_answered *answered, const char *tail, uint32_t tail_bytes,
                                     vb_direct_run *run);
__attribute__((warn_unused_result)) bool calendar_view_vb_direct_text(const vb_direct_run *run, core_str_t *text, bool *is_error);

#endif
