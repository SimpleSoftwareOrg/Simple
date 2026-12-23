#include <stdint.h>
#include <string.h>

#include "drafting_audit_fuzz_cases.h"
#include "systems/posting/foreign/posting_foreign.h"

enum { DRAFTING_AUDIT_STEP_PAYLOAD_MAX = 1536 };

static unsigned char drafting_audit_step_payload[DRAFTING_AUDIT_STEP_PAYLOAD_MAX];
static uint32_t drafting_audit_step_len;

static uint32_t drafting_audit_step_byte(const uint8_t *record, uint32_t index) {
    return record[index % 32u];
}

static void drafting_audit_step_id(uint8_t out[16], uint32_t number) {
    memset(out, 0, 16);
    out[0] = 0xE1u;
    out[12] = (uint8_t)(number >> 24);
    out[13] = (uint8_t)(number >> 16);
    out[14] = (uint8_t)(number >> 8);
    out[15] = (uint8_t)number;
}

static void drafting_audit_step_set(const uint8_t *record) {
    calendar_event_set event;
    memset(&event, 0, sizeof event);
    drafting_audit_step_id(event.event_id, drafting_audit_step_byte(record, 3));
    event.start_utc = (int64_t)drafting_audit_step_byte(record, 4) * 100;
    event.end_utc = event.start_utc + (int64_t)(drafting_audit_step_byte(record, 5) % 5u) - 2;
    event.brand = (uint8_t)(drafting_audit_step_byte(record, 6) % 10u);
    event.status = (uint8_t)(drafting_audit_step_byte(record, 7) % 6u);
    event.kind = (uint8_t)(drafting_audit_step_byte(record, 8) % 5u);
    event.flags = (uint8_t)(drafting_audit_step_byte(record, 9) % 3u);
    memcpy(drafting_audit_step_payload, &event, sizeof event);
    drafting_audit_step_len = sizeof event;
}

static void drafting_audit_step_text(const uint8_t *record, bool slug) {
    calendar_put_name event;
    uint32_t declared = drafting_audit_step_byte(record, 3) % 57u;
    memset(&event, 0, sizeof event);
    drafting_audit_step_id(event.event_id, drafting_audit_step_byte(record, 4));
    event.text_bytes = (uint16_t)declared;
    memcpy(drafting_audit_step_payload, &event, sizeof event);
    memset(drafting_audit_step_payload + sizeof event, slug ? 's' : 'n', declared);
    drafting_audit_step_len = (uint32_t)sizeof event + declared;
}

static void drafting_audit_step_removed(const uint8_t *record) {
    calendar_drop_event event;
    drafting_audit_step_id(event.event_id, drafting_audit_step_byte(record, 3));
    memcpy(drafting_audit_step_payload, &event, sizeof event);
    drafting_audit_step_len = sizeof event;
}

static void drafting_audit_step_content(const uint8_t *record) {
    calendar_event_content_set event;
    uint32_t declared;
    memset(&event, 0, sizeof event);
    drafting_audit_step_id(event.event_id, drafting_audit_step_byte(record, 3));
    declared = drafting_audit_step_byte(record, 4) & 1u ? 1025u : drafting_audit_step_byte(record, 5) % 1025u;
    event.djs_bytes = (uint16_t)declared;
    event.cut_fields = (drafting_audit_step_byte(record, 6) & 1u) != 0u
                       ? (uint16_t)(0x80u | (drafting_audit_step_byte(record, 7) & 0x7Fu))
                       : (uint16_t)(drafting_audit_step_byte(record, 7) & 0x7Fu);
    memcpy(drafting_audit_step_payload, &event, sizeof event);
    if (declared > 0u) memset(drafting_audit_step_payload + sizeof event, 'c', declared);
    drafting_audit_step_len = (uint32_t)sizeof event + declared;
}

static void drafting_audit_step_ticket_row(const uint8_t *record, calendar_ticket_row *row) {
    memset(row, 0, sizeof *row);
    row->price = (drafting_audit_step_byte(record, 4) & 1u) != 0u ? -1
                 : (int64_t)drafting_audit_step_byte(record, 5) * 100;
    row->per_couple = (uint8_t)(drafting_audit_step_byte(record, 6) % 3u);
    row->en_len = (uint8_t)((drafting_audit_step_byte(record, 7) % 3u) == 0u ? 65u
                            : drafting_audit_step_byte(record, 8) % 65u);
    row->bg_len = (uint8_t)((drafting_audit_step_byte(record, 9) % 3u) == 0u ? 129u
                            : drafting_audit_step_byte(record, 10) % 129u);
    memset(row->name_en, 't', sizeof row->name_en);
    memset(row->name_bg, 'b', sizeof row->name_bg);
}

static void drafting_audit_step_tickets(const uint8_t *record) {
    calendar_event_tickets_set event;
    calendar_ticket_row row;
    uint32_t count = drafting_audit_step_byte(record, 3) & 1u;
    memset(&event, 0, sizeof event);
    drafting_audit_step_id(event.event_id, drafting_audit_step_byte(record, 11));
    event.count = (uint8_t)count;
    event.cut = (uint8_t)(drafting_audit_step_byte(record, 12) % 3u);
    memcpy(drafting_audit_step_payload, &event, sizeof event);
    if (count > 0u) {
        drafting_audit_step_ticket_row(record, &row);
        memcpy(drafting_audit_step_payload + sizeof event, &row, sizeof row);
    }
    drafting_audit_step_len = (uint32_t)sizeof event + count * (uint32_t)CALENDAR_TICKET_ROW_BYTES;
}

static void drafting_audit_step_image_row(const uint8_t *record, calendar_image_row *row) {
    static const uint8_t var_lengths[4] = {0u, 1u, 32u, 33u};
    static const uint16_t url_lengths[5] = {0u, 8u, 9u, 256u, 257u};
    memset(row, 0, sizeof *row);
    row->order = (uint16_t)drafting_audit_step_byte(record, 4);
    row->var_len = var_lengths[drafting_audit_step_byte(record, 5) % 4u];
    row->url_len = url_lengths[drafting_audit_step_byte(record, 6) % 5u];
    memset(row->variant, (drafting_audit_step_byte(record, 7) & 1u) != 0u ? 'A' : 'a', sizeof row->variant);
    memset(row->url, 'u', sizeof row->url);
    if ((drafting_audit_step_byte(record, 8) & 1u) != 0u) memcpy(row->url, "https://", 8);
    else memcpy(row->url, "http://a", 8);
}

static void drafting_audit_step_images(const uint8_t *record) {
    calendar_event_images_set event;
    calendar_image_row row;
    uint32_t count = drafting_audit_step_byte(record, 3) & 1u;
    memset(&event, 0, sizeof event);
    drafting_audit_step_id(event.event_id, drafting_audit_step_byte(record, 9));
    event.count = (uint8_t)count;
    event.cut = (uint8_t)(drafting_audit_step_byte(record, 10) % 3u);
    memcpy(drafting_audit_step_payload, &event, sizeof event);
    if (count > 0u) {
        drafting_audit_step_image_row(record, &row);
        memcpy(drafting_audit_step_payload + sizeof event, &row, sizeof row);
    }
    drafting_audit_step_len = (uint32_t)sizeof event + count * (uint32_t)CALENDAR_IMAGE_ROW_BYTES;
}

static void drafting_audit_step_route(const uint8_t *record) {
    static const uint16_t route_ids[4] = {0u, 1u, 64u, 65u};
    editorial_route_set event;
    memset(&event, 0, sizeof event);
    event.route_id = route_ids[drafting_audit_step_byte(record, 3) % 4u];
    event.channel = (uint8_t)((drafting_audit_step_byte(record, 4) % 18u));
    event.brand = (uint8_t)((drafting_audit_step_byte(record, 5) % 10u));
    event.kind_mask = (uint8_t)((drafting_audit_step_byte(record, 6) % 17u));
    event.enabled = (uint8_t)(drafting_audit_step_byte(record, 7) % 3u);
    event.flags = (uint8_t)(drafting_audit_step_byte(record, 8) % 9u);
    event.lang[0] = (drafting_audit_step_byte(record, 9) & 1u) != 0u ? 'E' : 'e';
    event.lang[1] = (drafting_audit_step_byte(record, 10) & 1u) != 0u ? '1' : 'n';
    memcpy(drafting_audit_step_payload, &event, sizeof event);
    drafting_audit_step_len = sizeof event;
}

static void drafting_audit_step_channel(const uint8_t *record) {
    static const uint8_t name_sizes[3] = {0u, 1u, 32u};
    editorial_channel_set event;
    uint32_t tail_len;
    memset(&event, 0, sizeof event);
    event.channel = (uint8_t)((drafting_audit_step_byte(record, 3) % 18u));
    event.mode = (uint8_t)(drafting_audit_step_byte(record, 4) % 5u);
    event.enabled = (uint8_t)(drafting_audit_step_byte(record, 5) % 3u);
    event.lang_count = (uint8_t)(drafting_audit_step_byte(record, 6) % 6u);
    event.name_bytes = name_sizes[drafting_audit_step_byte(record, 7) % 3u];
    tail_len = event.name_bytes;
    memcpy(drafting_audit_step_payload, &event, sizeof event);
    if (tail_len > 0u) memset(drafting_audit_step_payload + sizeof event, 'n', tail_len);
    drafting_audit_step_len = (uint32_t)sizeof event + tail_len;
}

static void drafting_audit_step_window(const uint8_t *record) {
    static const uint16_t days[5] = {0u, 1u, 30u, 365u, 366u};
    editorial_planning_window_set event;
    memset(&event, 0, sizeof event);
    event.days_before = days[drafting_audit_step_byte(record, 3) % 5u];
    memcpy(drafting_audit_step_payload, &event, sizeof event);
    drafting_audit_step_len = sizeof event;
}

static void drafting_audit_step_tick(const uint8_t *record) {
    clock_tick event;
    memset(&event, 0, sizeof event);
    event.missed = (uint32_t)drafting_audit_step_byte(record, 3);
    event.at_s = (uint32_t)drafting_audit_step_byte(record, 4);
    event.asked_s = (uint32_t)drafting_audit_step_byte(record, 5);
    memcpy(drafting_audit_step_payload, &event, sizeof event);
    drafting_audit_step_len = sizeof event;
}

static void drafting_audit_step_form(const uint8_t *record) {
    editorial_route_form_set event;
    memset(&event, 0, sizeof event);
    event.route_id = (uint16_t)(drafting_audit_step_byte(record, 3) % 5u);
    event.channel = (uint8_t)(drafting_audit_step_byte(record, 4) % 5u);
    event.enabled = (uint8_t)(drafting_audit_step_byte(record, 5) % 3u);
    event.parts = (uint8_t)drafting_audit_step_byte(record, 6);
    event.date_style = (uint8_t)(drafting_audit_step_byte(record, 7) % 3u);
    event.image_max = (uint8_t)(drafting_audit_step_byte(record, 8) % 6u);
    event.text_max_chars = (uint16_t)drafting_audit_step_byte(record, 9);
    if ((drafting_audit_step_byte(record, 10) & 1u) != 0) memcpy(event.lang_two, "bg", sizeof event.lang_two);
    memcpy(drafting_audit_step_payload, &event, sizeof event);
    drafting_audit_step_len = sizeof event;
}

static void drafting_audit_step_zone(const uint8_t *record) {
    editorial_rule_zone_set event;
    memset(&event, 0, sizeof event);
    event.std_offset_s = (int32_t)drafting_audit_step_byte(record, 3) * 300;
    event.dst_offset_s = event.std_offset_s + (int32_t)(drafting_audit_step_byte(record, 4) % 3u) * 3600;
    event.dst_start_month = (uint8_t)(drafting_audit_step_byte(record, 5) % 14u);
    event.dst_end_month = (uint8_t)(drafting_audit_step_byte(record, 6) % 14u);
    memcpy(drafting_audit_step_payload, &event, sizeof event);
    drafting_audit_step_len = sizeof event;
}

static uint16_t drafting_audit_step_build_foreign(const uint8_t *record) {
    switch (drafting_audit_step_byte(record, 0) % 13u) {
        case 0: drafting_audit_step_set(record); return POSTING_FOREIGN_CALENDAR_EVENT_SET;
        case 1: drafting_audit_step_text(record, false); return POSTING_FOREIGN_CALENDAR_EVENT_NAMED;
        case 2: drafting_audit_step_text(record, true); return POSTING_FOREIGN_CALENDAR_EVENT_SLUGGED;
        case 3: drafting_audit_step_removed(record); return POSTING_FOREIGN_CALENDAR_EVENT_REMOVED;
        case 4: drafting_audit_step_content(record); return POSTING_FOREIGN_CALENDAR_EVENT_CONTENT_SET;
        case 5: drafting_audit_step_tickets(record); return POSTING_FOREIGN_CALENDAR_EVENT_TICKETS_SET;
        default: drafting_audit_step_images(record); return POSTING_FOREIGN_CALENDAR_EVENT_IMAGES_SET;
    }
}

static uint16_t drafting_audit_step_build_config(const uint8_t *record) {
    switch (drafting_audit_step_byte(record, 0) % 13u) {
        case 7: drafting_audit_step_route(record); return EDITORIAL_ROUTE_SET;
        case 8: drafting_audit_step_channel(record); return EDITORIAL_CHANNEL_SET;
        case 9: drafting_audit_step_window(record); return EDITORIAL_PLANNING_WINDOW_SET;
        case 10: drafting_audit_step_form(record); return EDITORIAL_ROUTE_FORM_SET;
        case 11: drafting_audit_step_zone(record); return EDITORIAL_RULE_ZONE_SET;
        default: drafting_audit_step_tick(record); return EDITORIAL_CLOCK_TICK;
    }
}

static uint16_t drafting_audit_step_build(const uint8_t *record) {
    if (drafting_audit_step_byte(record, 0) % 13u < 7u) return drafting_audit_step_build_foreign(record);
    return drafting_audit_step_build_config(record);
}

void drafting_audit_fuzz_step_case(const uint8_t *record, evtest *bench) {
    evtest_event wrapped;
    uint16_t kind;
    memset(drafting_audit_step_payload, 0, sizeof drafting_audit_step_payload);
    drafting_audit_step_len = 0u;
    kind = drafting_audit_step_build(record);
    memset(&wrapped, 0, sizeof wrapped);
    wrapped.kind = kind;
    wrapped.len = drafting_audit_step_len;
    wrapped.payload = drafting_audit_step_payload;
    wrapped.time_us = (int64_t)drafting_audit_step_byte(record, 21) * 1000000;
    wrapped.stored = true;
    (void)evtest_deliver(bench, &wrapped);
    (void)evtest_fold(bench, &wrapped);
}
