#include <string.h>

#include "ctest/ctest.h"
#include "lib/mod/clock/catalog/clock_catalog.h"
#include "systems/posting/foreign/posting_foreign.h"
#include "systems/posting/shared/posting_content/posting_content.h"
#include "systems/posting/shared/posting_event_times/tests/posting_dates_kit.h"

enum { PC_DATES_SEEDS = 12 };

static posting_content_state pc_dates_state;
static posting_content_state pc_dates_other;

static void pc_dates_id(uint8_t out[16], uint32_t number) {
    memset(out, 0, 16);
    out[0] = 0xE1u;
    out[14] = (uint8_t)((number >> 8) & 0xFFu);
    out[15] = (uint8_t)(number & 0xFFu);
}

static bool pc_dates_fold(const ev_head *head, const void *payload) {
    const ev_selector *selector = &posting_content_module.selectors[0];
    for (uint16_t index = 0; index < selector->fold_count; index++) {
        if (selector->folds[index].kind != head->kind) continue;
        selector->folds[index].fold(&pc_dates_state, head, payload);
        return true;
    }
    return false;
}

static bool pc_dates_put(const dates_kit_fact *fact) {
    static unsigned char room[sizeof(calendar_put_name) + 4];
    calendar_event_set event = {.start_utc = fact->end_utc - 60, .end_utc = fact->end_utc, .brand = 1, .status = 1};
    calendar_put_name name = {.text_bytes = 4};
    ev_head head = {.kind = POSTING_FOREIGN_CALENDAR_EVENT_SET, .len = sizeof event, .seq = 1};
    head.cause = fact->source_seq;
    head.time_us = fact->told_utc * 1000000;
    pc_dates_id(event.event_id, fact->number);
    if (fact->is_set) return pc_dates_fold(&head, &event);
    memcpy(name.event_id, event.event_id, 16);
    memcpy(room, &name, sizeof name);
    memcpy(room + sizeof name, "Four", 4);
    head.kind = POSTING_FOREIGN_CALENDAR_EVENT_NAMED;
    head.len = sizeof room;
    return pc_dates_fold(&head, room);
}

static bool pc_dates_tick(void) {
    static unsigned char room[sizeof(clock_tick)];
    ev_head head = {.kind = EDITORIAL_CLOCK_TICK, .len = sizeof room, .seq = 1};
    head.time_us = (int64_t)DATES_KIT_NOW_S * 1000000;
    return pc_dates_fold(&head, room);
}

static void pc_dates_history(ctest_t *test, dates_kit_order order, uint32_t seed) {
    memset(&pc_dates_state, 0, sizeof pc_dates_state);
    CHECK(test, pc_dates_tick());
    dates_kit_start(order, seed);
    for (uint32_t index = 0; index < DATES_KIT_FACTS; index++) {
        dates_kit_fact fact = dates_kit_at(index);
        CHECK(test, pc_dates_put(&fact));
    }
}

static bool pc_dates_holds(uint32_t number) {
    uint8_t event_id[16];
    pc_dates_id(event_id, number);
    for (uint32_t index = 0; index < POSTING_CONTENT_EVENTS_CAP; index++) {
        const posting_content_event *row = &pc_dates_state.events[index];
        if (row->used == 0 || memcmp(row->event_id, event_id, 16) != 0) continue;
        return row->has_core != 0 && row->end_utc == dates_kit_end(number);
    }
    return false;
}

static void pc_dates_check(ctest_t *test, dates_kit_order order, uint32_t seed) {
    uint32_t held = 0;
    pc_dates_history(test, order, seed);
    for (uint32_t number = 1; number <= DATES_KIT_EVENTS; number++) {
        if (dates_kit_is_upcoming(number) && pc_dates_holds(number)) held += 1u;
    }
    CHECK_EQ_U64(test, held, DATES_KIT_UPCOMING);
    pc_dates_other = pc_dates_state;
    pc_dates_history(test, order, seed);
    CHECK_EQ_I64(test, memcmp(&pc_dates_state, &pc_dates_other, sizeof pc_dates_state), 0);
}

static void t_pc_dates_log_order_keeps_every_upcoming_event(ctest_t *test) {
    pc_dates_check(test, DATES_KIT_LOG, 0);
}

static void t_pc_dates_any_event_order_keeps_every_upcoming_event(ctest_t *test) {
    for (uint32_t seed = 1; seed <= PC_DATES_SEEDS; seed++) pc_dates_check(test, DATES_KIT_ANY_EVENT, seed);
}

static void t_pc_dates_any_fact_order_keeps_every_upcoming_event(ctest_t *test) {
    for (uint32_t seed = 1; seed <= PC_DATES_SEEDS; seed++) pc_dates_check(test, DATES_KIT_ANY_FACT, seed);
}

CTEST_SUITE("posting_content_dates",
            {"log_order_keeps_every_upcoming_event", t_pc_dates_log_order_keeps_every_upcoming_event},
            {"any_event_order_keeps_every_upcoming_event", t_pc_dates_any_event_order_keeps_every_upcoming_event},
            {"any_fact_order_keeps_every_upcoming_event", t_pc_dates_any_fact_order_keeps_every_upcoming_event})
