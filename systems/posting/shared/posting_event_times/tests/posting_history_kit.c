#include <string.h>

#include "systems/posting/foreign/posting_foreign.h"
#include "systems/posting/shared/posting_event_times/tests/posting_history_kit.h"

enum { HISTORY_KIT_TIMES = 64, HISTORY_KIT_KINDS = 13 };

typedef struct history_kit_model {
    int64_t time_us[POSTING_EVENT_TIMES_KINDS];
    uint32_t stamp[POSTING_EVENT_TIMES_KINDS];
    int64_t removed_us;
} history_kit_model;

static history_kit_model history_kit_events[HISTORY_KIT_EVENTS];
static history_kit_fact history_kit_now;
static uint64_t history_kit_mixed;
static uint32_t history_kit_count;

static uint32_t history_kit_random(uint32_t bound) {
    uint64_t drawn;
    uint32_t low = 0;
    history_kit_mixed = history_kit_mixed * 6364136223846793005ull + 1442695040888963407ull;
    drawn = (history_kit_mixed >> 33) % bound;
    memcpy(&low, &drawn, sizeof low);
    return low;
}

void history_kit_start(uint64_t seed) {
    history_kit_mixed = seed;
    history_kit_count = 0;
    memset(history_kit_events, 0, sizeof history_kit_events);
    for (uint32_t event = 0; event < HISTORY_KIT_EVENTS; event++) history_kit_events[event].removed_us = -1;
}

void history_kit_id(uint8_t out[16], uint32_t event) {
    uint32_t number = event + 1u;
    memset(out, 0, 16);
    out[0] = 0xE1u;
    memcpy(out + 15, &number, 1);
}

void history_kit_text(char out[HISTORY_KIT_STAMP_BYTES], uint32_t stamp) {
    uint32_t left = stamp;
    for (uint32_t place = HISTORY_KIT_STAMP_BYTES; place > 0; place--) {
        out[place - 1u] = "0123456789"[left % 10u];
        left /= 10u;
    }
}

uint32_t history_kit_stamp(uint32_t event, posting_event_fact_kind kind) {
    return history_kit_events[event].stamp[kind];
}

int64_t history_kit_start_utc(uint32_t stamp) {
    return 4000000000 + (int64_t)stamp;
}

static void history_kit_put(uint16_t kind, uint32_t len) {
    history_kit_now.head = (ev_head){.kind = kind, .len = len, .seq = history_kit_count};
}

static void history_kit_core(const uint8_t event_id[16], uint32_t stamp) {
    calendar_event_set event = {.start_utc = history_kit_start_utc(stamp), .brand = 1, .status = 1};
    event.end_utc = event.start_utc + 60;
    memcpy(event.event_id, event_id, 16);
    memcpy(history_kit_now.payload, &event, sizeof event);
    history_kit_put(POSTING_FOREIGN_CALENDAR_EVENT_SET, sizeof event);
}

static void history_kit_name(const uint8_t event_id[16], uint32_t stamp, uint16_t kind) {
    calendar_put_name event = {.text_bytes = HISTORY_KIT_STAMP_BYTES};
    char text[HISTORY_KIT_STAMP_BYTES];
    history_kit_text(text, stamp);
    memcpy(event.event_id, event_id, 16);
    memcpy(history_kit_now.payload, &event, sizeof event);
    memcpy(history_kit_now.payload + sizeof event, text, sizeof text);
    history_kit_put(kind, sizeof event + sizeof text);
}

static void history_kit_content(const uint8_t event_id[16], uint32_t stamp) {
    calendar_event_content_set event = {.djs_bytes = HISTORY_KIT_STAMP_BYTES, .cut_fields = stamp % 2u == 0 ? 1u : 0u};
    char text[HISTORY_KIT_STAMP_BYTES];
    history_kit_text(text, stamp);
    memcpy(event.event_id, event_id, 16);
    memcpy(history_kit_now.payload, &event, sizeof event);
    memcpy(history_kit_now.payload + sizeof event, text, sizeof text);
    history_kit_put(POSTING_FOREIGN_CALENDAR_EVENT_CONTENT_SET, sizeof event + sizeof text);
}

static void history_kit_tickets(const uint8_t event_id[16], uint32_t stamp) {
    calendar_event_tickets_set event = {.count = 1, .cut = 1};
    calendar_ticket_row row = {.price = stamp};
    memcpy(event.event_id, event_id, 16);
    memcpy(history_kit_now.payload, &event, sizeof event);
    memcpy(history_kit_now.payload + sizeof event, &row, sizeof row);
    history_kit_put(POSTING_FOREIGN_CALENDAR_EVENT_TICKETS_SET, sizeof event + sizeof row);
}

static void history_kit_images(const uint8_t event_id[16], uint32_t stamp) {
    static const char url[] = "https://img.example.org/";
    calendar_event_images_set event = {.count = 1, .cut = 1};
    calendar_image_row row = {.var_len = 5, .variant = "cover"};
    char text[HISTORY_KIT_STAMP_BYTES];
    history_kit_text(text, stamp);
    memcpy(row.url, url, sizeof url - 1u);
    memcpy(row.url + sizeof url - 1u, text, sizeof text);
    row.url_len = sizeof url - 1u + sizeof text;
    memcpy(event.event_id, event_id, 16);
    memcpy(history_kit_now.payload, &event, sizeof event);
    memcpy(history_kit_now.payload + sizeof event, &row, sizeof row);
    history_kit_put(POSTING_FOREIGN_CALENDAR_EVENT_IMAGES_SET, sizeof event + sizeof row);
}

static void history_kit_fill(const uint8_t event_id[16], uint32_t kind, uint32_t stamp) {
    switch (kind) {
    case POSTING_EVENT_CORE: history_kit_core(event_id, stamp); break;
    case POSTING_EVENT_NAME: history_kit_name(event_id, stamp, POSTING_FOREIGN_CALENDAR_EVENT_NAMED); break;
    case POSTING_EVENT_SLUG: history_kit_name(event_id, stamp, POSTING_FOREIGN_CALENDAR_EVENT_SLUGGED); break;
    case POSTING_EVENT_CONTENT: history_kit_content(event_id, stamp); break;
    case POSTING_EVENT_TICKETS: history_kit_tickets(event_id, stamp); break;
    case POSTING_EVENT_IMAGES: history_kit_images(event_id, stamp); break;
    default:
        memcpy(history_kit_now.payload, event_id, 16);
        history_kit_put(POSTING_FOREIGN_CALENDAR_EVENT_REMOVED, 16);
        break;
    }
}

static void history_kit_remove(history_kit_model *held, int64_t time_us) {
    held->removed_us = time_us;
    for (uint32_t kind = 0; kind < POSTING_EVENT_TIMES_KINDS; kind++) {
        if (held->stamp[kind] != 0 && held->time_us[kind] <= time_us) held->stamp[kind] = 0;
    }
}

static void history_kit_learn(history_kit_model *held, uint32_t kind, int64_t time_us) {
    if (time_us < held->removed_us) return;
    if (kind >= POSTING_EVENT_TIMES_KINDS) {
        history_kit_remove(held, time_us);
        return;
    }
    if (held->stamp[kind] != 0 && time_us < held->time_us[kind]) return;
    held->stamp[kind] = history_kit_count;
    held->time_us[kind] = time_us;
}

const history_kit_fact *history_kit_next(void) {
    uint32_t event = history_kit_random(HISTORY_KIT_EVENTS);
    uint32_t drawn = history_kit_random(HISTORY_KIT_KINDS);
    uint32_t kind = drawn < 12u ? drawn % POSTING_EVENT_TIMES_KINDS : POSTING_EVENT_REMOVED;
    int64_t time_us = history_kit_random(HISTORY_KIT_TIMES);
    uint8_t event_id[16];
    history_kit_count += 1u;
    history_kit_id(event_id, event);
    history_kit_fill(event_id, kind, history_kit_count);
    history_kit_now.head.time_us = time_us;
    history_kit_learn(&history_kit_events[event], kind, time_us);
    return &history_kit_now;
}
