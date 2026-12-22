#include <stdint.h>
#include <string.h>

#include "drafting_audit_fuzz_cases.h"
#include "systems/posting/foreign/posting_foreign.h"

static int64_t drafting_audit_cap_time_us;

static uint8_t drafting_audit_cap_byte(const uint8_t *record, uint32_t index) {
    return record[index % 32u];
}

static void drafting_audit_cap_id(uint8_t out[16], uint32_t number) {
    memset(out, 0, 16);
    out[0] = 0xE1u;
    out[12] = (uint8_t)(number >> 24);
    out[13] = (uint8_t)(number >> 16);
    out[14] = (uint8_t)(number >> 8);
    out[15] = (uint8_t)number;
}

static void drafting_audit_cap_fold(evtest *bench, uint16_t kind, const void *payload, uint32_t len) {
    evtest_event wrapped;
    memset(&wrapped, 0, sizeof wrapped);
    wrapped.kind = kind;
    wrapped.len = len;
    wrapped.payload = payload;
    wrapped.time_us = 0;
    wrapped.stored = true;
    (void)evtest_fold(bench, &wrapped);
}

static void drafting_audit_cap_deliver(evtest *bench, uint16_t kind, const void *payload, uint32_t len) {
    evtest_event wrapped;
    memset(&wrapped, 0, sizeof wrapped);
    wrapped.kind = kind;
    wrapped.len = len;
    wrapped.payload = payload;
    wrapped.time_us = drafting_audit_cap_time_us;
    wrapped.stored = true;
    (void)evtest_deliver(bench, &wrapped);
    (void)evtest_fold(bench, &wrapped);
}

static void drafting_audit_cap_seed_events(const uint8_t *record, evtest *bench) {
    uint32_t count = 64u + (uint32_t)(drafting_audit_cap_byte(record, 2) & 1u);
    for (uint32_t number = 1; number <= count; number++) {
        calendar_event_set event;
        memset(&event, 0, sizeof event);
        drafting_audit_cap_id(event.event_id, number);
        event.start_utc = 100;
        event.end_utc = 200;
        event.brand = 1;
        event.status = 1;
        drafting_audit_cap_fold(bench, POSTING_FOREIGN_CALENDAR_EVENT_SET, &event, sizeof event);
    }
}

static void drafting_audit_cap_seed_posts(const uint8_t *record, evtest *bench, uint32_t event_number,
                                          uint32_t base_count) {
    uint32_t count = base_count + (uint32_t)(drafting_audit_cap_byte(record, 2) & 1u);
    for (uint32_t number = 1; number <= count; number++) {
        editorial_post_drafted event;
        memset(&event, 0, sizeof event);
        drafting_audit_cap_id(event.post_id, number);
        drafting_audit_cap_id(event.event_id, event_number);
        event.revision = 1;
        event.channel = 1;
        event.brand = 1;
        event.lang[0] = 'e';
        event.lang[1] = 'n';
        event.origin = 1;
        drafting_audit_cap_fold(bench, EDITORIAL_POST_DRAFTED, &event, sizeof event);
    }
}

static void drafting_audit_cap_seed_pubs(const uint8_t *record, evtest *bench) {
    uint32_t count = 4096u + (uint32_t)(drafting_audit_cap_byte(record, 2) & 1u);
    for (uint32_t number = 1; number <= count; number++) {
        editorial_pub_due event;
        memset(&event, 0, sizeof event);
        drafting_audit_cap_id(event.pub_id, number);
        drafting_audit_cap_id(event.post_id, number);
        event.revision = 1;
        event.channel = 1;
        event.mode = 1;
        drafting_audit_cap_fold(bench, EDITORIAL_PUB_DUE, &event, sizeof event);
    }
}

static void drafting_audit_cap_withdraw(const uint8_t *record, evtest *bench) {
    calendar_drop_event drop;
    drafting_audit_cap_seed_posts(record, bench, 1, 64u);
    drafting_audit_cap_id(drop.event_id, 1);
    drafting_audit_cap_deliver(bench, POSTING_FOREIGN_CALENDAR_EVENT_REMOVED, &drop, sizeof drop);
}

static void drafting_audit_cap_seed_live(evtest *bench, const uint8_t post_id[16], uint32_t number) {
    editorial_pub_due due;
    editorial_pub_live live;
    memset(&due, 0, sizeof due);
    drafting_audit_cap_id(due.pub_id, number);
    memcpy(due.post_id, post_id, 16);
    due.revision = 1;
    due.channel = 1;
    due.mode = 1;
    drafting_audit_cap_fold(bench, EDITORIAL_PUB_DUE, &due, sizeof due);
    memset(&live, 0, sizeof live);
    memcpy(live.pub_id, due.pub_id, 16);
    live.channel = 1;
    live.actor = 1;
    live.confirmed = 1;
    drafting_audit_cap_fold(bench, EDITORIAL_PUB_LIVE, &live, sizeof live);
}

static void drafting_audit_cap_attention(const uint8_t *record, evtest *bench) {
    uint32_t count = 64u + (uint32_t)(drafting_audit_cap_byte(record, 2) & 1u);
    editorial_post_drafted post;
    calendar_event_set event;
    memset(&post, 0, sizeof post);
    drafting_audit_cap_id(post.post_id, 1);
    drafting_audit_cap_id(post.event_id, 1);
    post.revision = 1;
    post.channel = 1;
    post.brand = 1;
    post.lang[0] = 'e';
    post.lang[1] = 'n';
    post.origin = 1;
    drafting_audit_cap_fold(bench, EDITORIAL_POST_DRAFTED, &post, sizeof post);
    for (uint32_t number = 1; number <= count; number++) {
        drafting_audit_cap_seed_live(bench, post.post_id, number);
    }
    memset(&event, 0, sizeof event);
    drafting_audit_cap_id(event.event_id, 1);
    event.start_utc = 1000;
    event.end_utc = 2000;
    event.brand = 1;
    event.status = 4;
    drafting_audit_cap_deliver(bench, POSTING_FOREIGN_CALENDAR_EVENT_SET, &event, sizeof event);
}

static void drafting_audit_cap_tick_config(evtest *bench) {
    editorial_channel_set channel = {.channel = 1, .mode = 1, .enabled = 1, .lang_count = 1, .name_bytes = 1};
    editorial_route_set route = {.route_id = 1, .channel = 1, .brand = 1, .kind_mask = 1, .enabled = 1};
    unsigned char buffer[16];
    memset(buffer, 0, sizeof buffer);
    memcpy(buffer, &channel, sizeof channel);
    buffer[sizeof channel] = 'c';
    route.lang[0] = 'e';
    route.lang[1] = 'n';
    drafting_audit_cap_fold(bench, EDITORIAL_CHANNEL_SET, buffer, (uint32_t)(sizeof channel + 1u));
    drafting_audit_cap_fold(bench, EDITORIAL_ROUTE_SET, &route, sizeof route);
}

static void drafting_audit_cap_tick_events(const uint8_t *record, evtest *bench) {
    uint32_t count = 16u + (uint32_t)(drafting_audit_cap_byte(record, 2) & 1u);
    for (uint32_t number = 1; number <= count; number++) {
        calendar_event_set event;
        memset(&event, 0, sizeof event);
        drafting_audit_cap_id(event.event_id, number);
        event.start_utc = 1400000000;
        event.end_utc = 1400000100;
        event.brand = 1;
        event.status = 1;
        drafting_audit_cap_fold(bench, POSTING_FOREIGN_CALENDAR_EVENT_SET, &event, sizeof event);
    }
}

static void drafting_audit_cap_tick(const uint8_t *record, evtest *bench) {
    clock_tick tick;
    drafting_audit_cap_tick_config(bench);
    drafting_audit_cap_tick_events(record, bench);
    memset(&tick, 0, sizeof tick);
    drafting_audit_cap_time_us = (int64_t)(1400000000 - 1000) * 1000000;
    drafting_audit_cap_deliver(bench, EDITORIAL_CLOCK_TICK, &tick, sizeof tick);
}

void drafting_audit_fuzz_capacity_case(const uint8_t *record, drafting_state *state, evtest *bench) {
    uint32_t scenario = drafting_audit_cap_byte(record, 1) % 6u;
    (void)state;
    if (scenario == 0u) {
        drafting_audit_cap_seed_events(record, bench);
    } else if (scenario == 1u) {
        drafting_audit_cap_seed_posts(record, bench, 1, 2048u);
    } else if (scenario == 2u) {
        drafting_audit_cap_seed_pubs(record, bench);
    } else if (scenario == 3u) {
        drafting_audit_cap_withdraw(record, bench);
    } else if (scenario == 4u) {
        drafting_audit_cap_attention(record, bench);
    } else {
        drafting_audit_cap_tick(record, bench);
    }
}
