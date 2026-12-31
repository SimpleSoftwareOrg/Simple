#include "apps/club/face/tests/invented/invented_calendar.h"

#include <string.h>

#include "apps/club/face/tests/invented/invented_calendar_internal.h"
#include "lib/fmt/eutime/eutime.h"
#include "lib/sim/testfit/testfit.h"
#include "lib/rt/evcontract/evcontract.h"
#include "lib/rt/evdecl/evdecl.h"
#include "lib/view/words/words.h"
#include "systems/venue/calendar/catalog/calendar_catalog.h"

enum {
    INVENTED_CALENDAR_MINUTE_S = 60,
    INVENTED_CALENDAR_SERIES_MARK = 0x5Eu,
    INVENTED_CALENDAR_COMING_FIRST = 6u,
    INVENTED_CALENDAR_COMING_TOTAL = 41u,
    INVENTED_CALENDAR_COMING_MOST = 64u,
    INVENTED_CALENDAR_BRAND_ID = 1u,
    INVENTED_CALENDAR_STATUS_COMPLETED = 2u,
    INVENTED_CALENDAR_KIND_PARTY = 1u,
    INVENTED_CALENDAR_KIND_SOCIAL = 2u,
    INVENTED_CALENDAR_FLAG_SOLD_OUT = 1u,
    INVENTED_CALENDAR_PAYLOAD_BYTES = 160u
};

typedef struct invented_calendar_event_spec {
    uint32_t number;
    int32_t night_offset;
    int32_t start_minute;
    int32_t end_minute;
    uint8_t status;
    uint8_t kind;
    uint8_t flags;
    uint8_t series_number;
    const char *name;
    const char *slug;
} invented_calendar_event_spec;

const invented_family invented_family_calendar = {.name = "calendar", .steps = NULL, .step_count = 0};

static const char INVENTED_CALENDAR_BRAND_NAME[] = "Club Example";
static const char INVENTED_CALENDAR_BRAND_URL[] = "https://events.example.org/e/";
static const char INVENTED_CALENDAR_SERIES_NAME[] = "Series Example";

static const invented_calendar_event_spec INVENTED_CALENDAR_EVENTS[5] = {
    {INVENTED_EVENT_LAST, -1, 1320, 1680, INVENTED_CALENDAR_STATUS_COMPLETED, INVENTED_CALENDAR_KIND_PARTY, 0, 0,
     "Last Night Example", "last-night-example"},
    {INVENTED_EVENT_TONIGHT, 0, 1320, 1680, VENUE_CALENDAR_STATUS_PUBLISHED, INVENTED_CALENDAR_KIND_PARTY, 0, 1,
     "Tonight Example", "tonight-example"},
    {INVENTED_EVENT_NEXT_SOLD_OUT, 1, 1200, 1410, VENUE_CALENDAR_STATUS_PUBLISHED, INVENTED_CALENDAR_KIND_SOCIAL,
     INVENTED_CALENDAR_FLAG_SOLD_OUT, 0, "Next Sold Out Example", "next-sold-out-example"},
    {INVENTED_EVENT_NEXT_PLAIN, 1, 1380, 1740, VENUE_CALENDAR_STATUS_PUBLISHED, INVENTED_CALENDAR_KIND_PARTY, 0, 0,
     "Next Plain Example", "next-plain-example"},
    {INVENTED_EVENT_LATER, 5, 1500, 1800, VENUE_CALENDAR_STATUS_PUBLISHED, INVENTED_CALENDAR_KIND_PARTY, 0, 0,
     "Later Example", "later-example"}};

void invented_event_id(uint32_t event, uint8_t identity[16]) {
    invented_calendar_write_event_id(event, identity);
}

static void invented_calendar_series_id(uint32_t series, uint8_t identity[16]) {
    memset(identity, 0, 16);
    identity[0] = INVENTED_CALENDAR_SERIES_MARK;
    identity[15] = testfit_u8(series);
}

static void invented_calendar_fold_event(venue_calendar_calendar *calendar, uint16_t kind, const void *payload,
                                         uint32_t bytes) {
    ev_head head = {.len = bytes, .kind = kind, .seq = 1, .time_us = 0};
    invented_calendar_fold_into(&venue_calendar_module, calendar, &head, payload);
}

static void invented_calendar_add_brand(venue_calendar_calendar *calendar) {
    unsigned char buffer[INVENTED_CALENDAR_PAYLOAD_BYTES];
    size_t name_len = strlen(INVENTED_CALENDAR_BRAND_NAME);
    size_t url_len = strlen(INVENTED_CALENDAR_BRAND_URL);
    if (name_len > VENUE_CALENDAR_BRAND_NAME || url_len > VENUE_CALENDAR_BRAND_URL) {
        return;
    }
    calendar_brand_set fact = {.brand = INVENTED_CALENDAR_BRAND_ID,
                               .name_bytes = testfit_u8(name_len),
                               .url_bytes = testfit_u8(url_len)};
    memset(buffer, 0, sizeof buffer);
    memcpy(buffer, &fact, sizeof fact);
    memcpy(buffer + sizeof fact, INVENTED_CALENDAR_BRAND_NAME, name_len);
    memcpy(buffer + sizeof fact + name_len, INVENTED_CALENDAR_BRAND_URL, url_len);
    invented_calendar_fold_event(calendar, CALENDAR_BRAND_SET, buffer, testfit_u32(sizeof fact + name_len + url_len));
}

static void invented_calendar_fold_text(venue_calendar_calendar *calendar, uint32_t event, uint16_t kind,
                                        core_str_t text) {
    unsigned char buffer[INVENTED_CALENDAR_PAYLOAD_BYTES];
    size_t bounded = text.len < VENUE_CALENDAR_TEXT ? text.len : VENUE_CALENDAR_TEXT - 1u;
    calendar_put_name fact = {.text_bytes = testfit_u16(bounded)};
    invented_event_id(event, fact.event_id);
    memset(buffer, 0, sizeof buffer);
    memcpy(buffer, &fact, sizeof fact);
    if (bounded > 0u) {
        memcpy(buffer + sizeof fact, text.ptr, bounded);
    }
    invented_calendar_fold_event(calendar, kind, buffer, testfit_u32(sizeof fact + bounded));
}

static void invented_calendar_fold_series(venue_calendar_calendar *calendar, invented_words words, uint32_t *turn) {
    unsigned char buffer[INVENTED_CALENDAR_PAYLOAD_BYTES];
    char text[VENUE_CALENDAR_TEXT];
    uint32_t length = testfit_u32(strlen(INVENTED_CALENDAR_SERIES_NAME));
    calendar_put_series fact;
    memset(&fact, 0, sizeof fact);
    invented_calendar_series_id(1u, fact.series_id);
    if (words == INVENTED_HOSTILE || words == INVENTED_LONG) {
        length = invented_calendar_pick_bytes(text, sizeof text, words, turn);
    } else if (length < sizeof text) {
        memcpy(text, INVENTED_CALENDAR_SERIES_NAME, length);
    }
    fact.name_bytes = length < sizeof text ? testfit_u16(length) : 0u;
    memset(buffer, 0, sizeof buffer);
    memcpy(buffer, &fact, sizeof fact);
    memcpy(buffer + sizeof fact, text, fact.name_bytes);
    invented_calendar_fold_event(calendar, CALENDAR_SERIES_SET, buffer, testfit_u32(sizeof fact + fact.name_bytes));
}

static void invented_calendar_link_series(venue_calendar_calendar *calendar, uint32_t event, uint32_t series) {
    calendar_put_event_series fact;
    memset(&fact, 0, sizeof fact);
    invented_event_id(event, fact.event_id);
    invented_calendar_series_id(series, fact.series_id);
    invented_calendar_fold_event(calendar, CALENDAR_EVENT_SERIES_SET, &fact, sizeof fact);
}

static int64_t invented_calendar_utc(int32_t day, int32_t minute_of_day) {
    int32_t days_ahead = minute_of_day / 1440;
    int32_t minute = minute_of_day % 1440;
    return eutime_local_to_utc(day + days_ahead, minute * INVENTED_CALENDAR_MINUTE_S, INVENTED_OFFSET_S);
}

static void invented_calendar_put_text_pair(venue_calendar_calendar *calendar, const invented_calendar_event_spec *spec,
                                            invented_words words, uint32_t *turn) {
    char place[VENUE_CALENDAR_TEXT];
    if (words == INVENTED_HOSTILE || words == INVENTED_LONG) {
        uint32_t length = invented_calendar_pick_bytes(place, sizeof place, words, turn);
        invented_calendar_fold_text(calendar, spec->number, CALENDAR_EVENT_NAMED, (core_str_t){place, length});
        length = invented_calendar_pick_bytes(place, sizeof place, words, turn);
        invented_calendar_fold_text(calendar, spec->number, CALENDAR_EVENT_SLUGGED, (core_str_t){place, length});
        return;
    }
    invented_calendar_fold_text(calendar, spec->number, CALENDAR_EVENT_NAMED, core_str_from_cstr(spec->name));
    invented_calendar_fold_text(calendar, spec->number, CALENDAR_EVENT_SLUGGED, core_str_from_cstr(spec->slug));
}

static void invented_calendar_add_event(venue_calendar_calendar *calendar, const invented_calendar_event_spec *spec,
                                        invented_words words, uint32_t *turn) {
    int32_t base = words_shown_day(INVENTED_NOW_S, INVENTED_OFFSET_S);
    calendar_event_set fact;
    memset(&fact, 0, sizeof fact);
    invented_event_id(spec->number, fact.event_id);
    fact.start_utc = invented_calendar_utc(base + spec->night_offset, spec->start_minute);
    fact.end_utc = invented_calendar_utc(base + spec->night_offset, spec->end_minute);
    fact.brand = INVENTED_CALENDAR_BRAND_ID;
    fact.status = spec->status;
    fact.kind = spec->kind;
    fact.flags = spec->flags;
    invented_calendar_fold_event(calendar, CALENDAR_EVENT_SET, &fact, sizeof fact);
    invented_calendar_put_text_pair(calendar, spec, words, turn);
    if (spec->series_number != 0u) {
        invented_calendar_link_series(calendar, spec->number, spec->series_number);
    }
}

static void invented_calendar_add_one_extra(venue_calendar_calendar *calendar, uint32_t number, int32_t offset) {
    char name[VENUE_CALENDAR_TEXT];
    char slug[VENUE_CALENDAR_TEXT];
    core_buf_t name_buf;
    core_buf_t slug_buf;
    uint32_t turn = 0;
    CORE_BUF_START(&name_buf, name);
    CORE_BUF_START(&slug_buf, slug);
    core_buf_put_str(&name_buf, core_str_from_cstr("Coming Example "));
    core_buf_put_u64(&name_buf, number);
    core_buf_put_str(&slug_buf, core_str_from_cstr("coming-example-"));
    core_buf_put_u64(&slug_buf, number);
    invented_calendar_event_spec spec = {number, offset, 1320, 1680, VENUE_CALENDAR_STATUS_PUBLISHED,
                                         INVENTED_CALENDAR_KIND_PARTY, 0, 0, name, slug};
    invented_calendar_add_event(calendar, &spec, INVENTED_SHORT, &turn);
}

static void invented_calendar_add_extra(venue_calendar_calendar *calendar, uint32_t first_event, uint32_t count,
                                        int32_t first_offset) {
    for (uint32_t index = 0; index < count; index++) {
        invented_calendar_add_one_extra(calendar, first_event + index, first_offset + (int32_t)index);
    }
}

static void invented_calendar_populate(invented_words words, venue_calendar_calendar *calendar,
                                       venue_calendar_content *content) {
    uint32_t turn = 0;
    invented_calendar_add_brand(calendar);
    invented_calendar_fold_series(calendar, words, &turn);
    for (uint32_t index = 0; index < 5u; index++) {
        invented_calendar_add_event(calendar, &INVENTED_CALENDAR_EVENTS[index], words, &turn);
    }
    invented_calendar_fill_contents(content, words, &turn);
    if (words == INVENTED_FULL) {
        invented_calendar_add_extra(calendar, INVENTED_CALENDAR_COMING_FIRST, INVENTED_CALENDAR_COMING_TOTAL, 6);
    }
}

bool invented_calendar_fill(invented_words words, venue_calendar_calendar *calendar, venue_calendar_content *content) {
    if (calendar == NULL || content == NULL || !invented_calendar_words_valid(words)) {
        return false;
    }
    memset(calendar, 0, sizeof *calendar);
    memset(content, 0, sizeof *content);
    if (words == INVENTED_EMPTY) {
        return true;
    }
    invented_calendar_populate(words, calendar, content);
    return true;
}

bool invented_calendar_coming(uint32_t coming, venue_calendar_calendar *calendar, venue_calendar_content *content) {
    if (calendar == NULL || content == NULL || coming > INVENTED_CALENDAR_COMING_MOST) {
        return false;
    }
    memset(calendar, 0, sizeof *calendar);
    memset(content, 0, sizeof *content);
    invented_calendar_add_brand(calendar);
    invented_calendar_add_extra(calendar, 1u, coming, 0);
    return true;
}

bool invented_calendar_remove(uint32_t event, venue_calendar_calendar *calendar, venue_calendar_content *content) {
    calendar_drop_event drop;
    bool in_calendar;
    bool in_content;
    if (calendar == NULL || content == NULL || event == 0u) {
        return false;
    }
    invented_event_id(event, drop.event_id);
    in_calendar = venue_calendar_event(calendar, drop.event_id) != NULL;
    in_content = venue_calendar_content_of(content, drop.event_id) != NULL;
    if (!in_calendar && !in_content) {
        return false;
    }
    ev_head drop_head = {.len = sizeof drop, .kind = CALENDAR_EVENT_REMOVED, .seq = 1, .time_us = 0};
    invented_calendar_fold_event(calendar, CALENDAR_EVENT_REMOVED, &drop, sizeof drop);
    invented_calendar_fold_into(&venue_calendar_content_module, content, &drop_head, &drop);
    return true;
}
